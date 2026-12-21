/* v-expr.cc -- Lowering of V expressions to GENERIC.
   Copyright (C) 2026 Free Software Foundation, Inc.

GCC is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation; either version 3, or (at your option) any later
version.

GCC is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with GCC; see the file COPYING3.  If not see
<http://www.gnu.org/licenses/>.  */

#include "v-system.h"
#include "stringpool.h"
#include "stor-layout.h"
#include "fold-const.h"
#include "tree-iterator.h"
#include "gimple-expr.h"
#include "gimplify.h"
#include "function.h"
#include "realmpfr.h"
#include "builtins.h"
#include "v-lower.h"
#include "diagnostics/buffering.h"

namespace vfe {

GlobalInfo *find_global (Module *m, const std::string &name);
tree global_value (GlobalInfo *g);

/* ---------------------------------------------------------------------
   Small helpers.  */

static tree
find_field (tree type, const char *name)
{
  for (tree f = TYPE_FIELDS (type); f; f = DECL_CHAIN (f))
    if (DECL_NAME (f) && strcmp (IDENTIFIER_POINTER (DECL_NAME (f)), name) == 0)
      return f;
  return NULL_TREE;
}

static tree
component (tree obj, const char *name)
{
  tree f = find_field (TREE_TYPE (obj), name);
  gcc_assert (f);
  return build3 (COMPONENT_REF, TREE_TYPE (f), obj, f, NULL_TREE);
}

tree
arr_field (tree arr, const char *name)
{
  return component (arr, name);
}

tree
str_field (tree s, const char *name)
{
  return component (s, name);
}

tree
opt_state (tree opt)
{
  return component (opt, "state");
}

tree
opt_data (tree opt)
{
  return component (opt, "data");
}

/* Whether a `mut` parameter of type T is an option that refers to the
   value of the caller.  */

bool
mut_opt_param_p (VType *t)
{
  VType *u = unalias (t);
  return u && u->kind == TK_OPTION && u->elem
	 && unalias (u->elem)->kind != TK_VOID;
}

/* The field NAME of what the `mut a ?T` parameter D points to.  */

static tree
mut_opt_field (tree d, const char *name)
{
  tree pt = build_pointer_type (gcc_mut_opt_type ());
  return component (build_simple_mem_ref (fold_convert (pt, d)), name);
}

/* The address of the value that the option of type OPT that D points to
   refers to, null if it is none.  */

tree
mut_opt_value (tree d, VType *opt)
{
  return fold_convert (build_pointer_type (gcc_type (unalias (opt)->elem)),
		       mut_opt_field (d, "value"));
}

/* The same, as it is now, in a temporary.  */

tree
mut_opt_payload (FnCtx &fc, tree d, VType *opt)
{
  tree v = mut_opt_value (d, opt);
  tree p = fc.tmp (TREE_TYPE (v));
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (p), p, v));
  return p;
}

/* A copy of the option of type OPT that D points to.  */

Value
mut_opt_read (FnCtx &fc, tree d, VType *opt)
{
  tree gt = gcc_type (opt), o = fc.tmp (gt);
  tree p = mut_opt_payload (fc, d, opt);
  fc.add (build2 (MODIFY_EXPR, gt, o, option_none (opt).t));
  tree some = alloc_stmt_list ();
  append_to_statement_list_force
    (build2 (MODIFY_EXPR, TREE_TYPE (opt_data (o)), opt_data (o),
	     build_simple_mem_ref (p)), &some);
  append_to_statement_list_force
    (build2 (MODIFY_EXPR, unsigned_char_type_node, opt_state (o),
	     build_zero_cst (unsigned_char_type_node)), &some);
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (NE_EXPR, boolean_type_node, p,
			  build_zero_cst (TREE_TYPE (p))),
		  some, build_empty_stmt (UNKNOWN_LOCATION)));
  Value r (o, opt);
  r.lvalue = true;
  r.mut_opt = d;
  return r;
}

/* The address of the value of the option at H, of type OPT, or null if it
   is none.  */

static tree
option_payload_address (tree h, VType *opt)
{
  tree o = build_simple_mem_ref (h);
  return build3 (COND_EXPR, ptr_type_node,
		 build2 (EQ_EXPR, boolean_type_node, opt_state (o),
			 build_zero_cst (unsigned_char_type_node)),
		 fold_convert (ptr_type_node,
			       build_fold_addr_expr (component (o, "data"))),
		 null_pointer_node);
}

/* Give the option of type OPT that D points to the value V.  As with the
   official compiler, the value that it referred to stays as it is.  */

void
mut_opt_store (FnCtx &fc, tree d, VType *opt, tree v)
{
  tree gt = gcc_type (opt), r = fc.tmp (gt);
  fc.add (build2 (MODIFY_EXPR, gt, r, v));
  tree value = mut_opt_field (d, "value");
  fc.push_stmts ();
  tree box = heap_box (fc, Value (opt_data (r), unalias (opt)->elem)).t;
  fc.add (build2 (MODIFY_EXPR, ptr_type_node, value,
		  fold_convert (ptr_type_node, box)));
  tree some = fc.pop_stmts ();
  tree here = build3 (COND_EXPR, void_type_node,
		      build2 (EQ_EXPR, boolean_type_node, opt_state (r),
			      build_zero_cst (unsigned_char_type_node)),
		      some, build2 (MODIFY_EXPR, ptr_type_node, value,
				    null_pointer_node));
  fc.push_stmts ();
  tree h = fc.tmp (build_pointer_type (gt));
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (h), h,
		  fold_convert (TREE_TYPE (h), mut_opt_field (d, "home"))));
  fc.add (build2 (MODIFY_EXPR, gt, build_simple_mem_ref (h), r));
  fc.add (build2 (MODIFY_EXPR, ptr_type_node, value,
		  option_payload_address (h, opt)));
  tree home = fc.pop_stmts ();
  fc.add (build3 (COND_EXPR, void_type_node, mut_opt_field (d, "now"), home,
		  here));
}

/* What to pass to a `mut a ?T` parameter of the type OPT: the address of a
   new option that refers to what VALUE points to, or with HOME, to the
   value of the option that HOME points to, which gets what the call
   assigns to the parameter.  It is on the heap if the function may keep
   it, as KEPT tells, or runs in another thread.  */

tree
mut_opt_address (FnCtx &fc, VType *opt, tree value, tree home, bool kept)
{
  tree gt = gcc_type (opt), dt = gcc_mut_opt_type (), d;
  if (kept || fc.spawn_args)
    {
      d = fc.tmp (build_pointer_type (dt));
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (d), d,
		      fold_convert (TREE_TYPE (d),
				    build_alloc (TYPE_SIZE_UNIT (dt)))));
    }
  else
    {
      tree v = fc.tmp (dt);
      v_mark_addressable (v);
      d = build_fold_addr_expr (v);
    }
  tree h = NULL_TREE;
  if (home)
    {
      h = fc.tmp (build_pointer_type (gt));
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (h), h,
		      fold_convert (TREE_TYPE (h), home)));
      value = option_payload_address (h, opt);
    }
  tree was = fc.tmp (ptr_type_node);
  fc.add (build2 (MODIFY_EXPR, ptr_type_node, was,
		  fold_convert (ptr_type_node, value)));
  tree f = mut_opt_field (d, "value");
  fc.add (build2 (MODIFY_EXPR, ptr_type_node, f, was));
  fc.add (build2 (MODIFY_EXPR, ptr_type_node, mut_opt_field (d, "home"),
		  h ? fold_convert (ptr_type_node, h) : null_pointer_node));
  bool now = h && fc.spawn_args;
  fc.add (build2 (MODIFY_EXPR, boolean_type_node, mut_opt_field (d, "now"),
		  now ? boolean_true_node : boolean_false_node));
  if (h && !now)
    {
      /* Another value is that of the caller's option from then on.  */
      fc.push_stmts ();
      Value n = mut_opt_read (fc, d, opt);
      fc.add (build2 (MODIFY_EXPR, gt, build_simple_mem_ref (h), n.t));
      tree store = fc.pop_stmts ();
      fc.after_call.push_back
	(build3 (COND_EXPR, void_type_node,
		 build2 (NE_EXPR, boolean_type_node, f, was), store,
		 build_empty_stmt (UNKNOWN_LOCATION)));
    }
  return fold_convert (build_pointer_type (gt), d);
}

tree
res_err (tree res)
{
  return component (res, "err");
}

tree
save_to_tmp (FnCtx &fc, tree t)
{
  if (t == error_mark_node)
    return t;
  if (TREE_CONSTANT (t) || DECL_P (t))
    return t;
  tree v = fc.tmp (TREE_TYPE (t));
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (v), v, t));
  return v;
}

/* The value of T as it is now, also if T is a variable: what is evaluated
   after it may change what T reads.  */

tree
read_now (FnCtx &fc, tree t)
{
  if (t == error_mark_node || TREE_CONSTANT (t) || fc.discard)
    return t;
  tree v = fc.tmp (TREE_TYPE (t));
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (v), v, t));
  return v;
}

/* Whether evaluating one of the expressions of LIST after number I may
   change what number I reads.  */

bool
later_changes (const std::vector<Expr *> &list, size_t i)
{
  for (size_t j = i + 1; j < list.size (); j++)
    if (may_change_state (list[j]))
      return true;
  return false;
}

tree
stabilize (FnCtx &fc, tree t)
{
  return save_to_tmp (fc, t);
}

tree
addr_of (FnCtx &fc, Value v)
{
  tree t = v.t;
  if (!v.lvalue && !DECL_P (t) && TREE_CODE (t) != COMPONENT_REF
      && TREE_CODE (t) != ARRAY_REF && TREE_CODE (t) != MEM_REF
      && TREE_CODE (t) != INDIRECT_REF)
    t = save_to_tmp (fc, t);
  v_mark_addressable (t);
  return build_fold_addr_expr (t);
}

Value
deref (Value v)
{
  VType *t = unalias (v.type);
  if (t->kind != TK_PTR)
    return v;
  Value r (build_simple_mem_ref (v.t), t->elem);
  r.lvalue = true;
  r.is_mut = true;
  return r;
}

/* What the reference V refers to, as a place that may be modified if the
   reference may be, or is the result of a call.  */

Value
deref_place (Value v)
{
  Value r = deref (v);
  r.is_mut = v.is_mut || !v.lvalue || v.mut_ref;
  r.imm_field = v.imm_field;
  r.imm_owner = v.imm_owner;
  return r;
}

bool
type_contains_pointers (VType *t)
{
  t = unalias (t);
  if (!t)
    return false;
  switch (t->kind)
    {
    case TK_BOOL: case TK_INT: case TK_FLOAT: case TK_ENUM: case TK_INT_LIT:
    case TK_FLOAT_LIT: case TK_VOID:
      return false;
    case TK_FIXED:
      return type_contains_pointers (t->elem);
    case TK_STRUCT:
      resolve_struct (t);
      for (auto &f : t->st->fields)
	if (type_contains_pointers (f.type))
	  return true;
      return false;
    case TK_TUPLE:
      for (auto *e : t->elems)
	if (type_contains_pointers (e))
	  return true;
      return false;
    case TK_OPTION:
      return type_contains_pointers (t->elem);
    default:
      return true;
    }
}

tree
elem_size_tree (VType *t)
{
  tree gt = gcc_type (t);
  if (gt == void_type_node)
    return isize_cst (0);
  return fold_convert (v_int_type (), TYPE_SIZE_UNIT (gt));
}

static tree
empty_string ()
{
  return build_v_string ("");
}

Value
zero_val (VType *t)
{
  VType *u = unalias (t);
  if (!u || is_error (u))
    return error_value ();
  tree gt = gcc_type (t);
  if (u->kind == TK_STRING)
    return Value (empty_string (), t);
  if (u->kind == TK_VOID)
    return Value (NULL_TREE, t);
  /* An option starts out as none, not as a present zero.  */
  if (u->kind == TK_OPTION)
    {
      Value n = option_none (t);
      TREE_CONSTANT (n.t) = 1;
      return n;
    }
  if (u->kind == TK_FIXED && u->len > 0)
    {
      Value z = zero_val (u->elem);
      if (z.ok () && !initializer_zerop (z.t))
	{
	  vec<constructor_elt, va_gc> *ce = NULL;
	  CONSTRUCTOR_APPEND_ELT (ce, build2 (RANGE_EXPR, sizetype,
					      size_zero_node,
					      size_int (u->len - 1)), z.t);
	  tree c = build_constructor (gt, ce);
	  TREE_CONSTANT (c) = TREE_CONSTANT (z.t);
	  TREE_STATIC (c) = TREE_CONSTANT (z.t);
	  return Value (c, t);
	}
    }
  if (u->kind == TK_STRUCT)
    {
      resolve_struct (u);
      complete_struct (u);
      vec<constructor_elt, va_gc> *ce = NULL;
      bool any = false;
      for (auto &f : u->st->fields)
	{
	  VType *ft = unalias (f.type);
	  if (ft && (ft->kind == TK_STRING || ft->kind == TK_STRUCT
		     || ft->kind == TK_OPTION || ft->kind == TK_FIXED
		     || ft->kind == TK_SUM || ft->kind == TK_ENUM))
	    {
	      Value z = zero_val (f.type);
	      if (z.ok () && !(TREE_CODE (z.t) == CONSTRUCTOR
			       && CONSTRUCTOR_NELTS (z.t) == 0)
		  && (ft->kind != TK_FIXED || !initializer_zerop (z.t)))
		{
		  CONSTRUCTOR_APPEND_ELT (ce, f.field, z.t);
		  any = true;
		  if (u->st->is_union)
		    break;
		}
	    }
	}
      if (!any)
	return Value (build_constructor (gt, NULL), t);
      tree c = build_constructor (gt, ce);
      TREE_CONSTANT (c) = 1;
      TREE_STATIC (c) = 1;
      return Value (c, t);
    }
  /* A sum holds the zero value of its first variant, as with the
     official compiler: none for an option, also in a struct.  */
  if (u->kind == TK_SUM)
    {
      const std::vector<VType *> &vs = sum_variants (u);
      if (!vs.empty () && vs[0] && unalias (vs[0])->kind != TK_STRING)
	{
	  Value z = zero_val (vs[0]);
	  if (z.ok () && z.t && !initializer_zerop (z.t))
	    return make_sum (t, 0, z.t);
	}
    }
  /* An enum starts out as its first value, as with the official
     compiler, but for a flag enum, which starts out empty.  */
  if (u->kind == TK_ENUM)
    {
      resolve_enum (u);
      if (u->en && !u->en->is_flag && !u->en->values.empty ()
	  && u->en->values[0] != 0)
	return Value (build_int_cst (gt, u->en->values[0]), t);
    }
  if (AGGREGATE_TYPE_P (gt))
    return Value (build_constructor (gt, NULL), t);
  return Value (build_zero_cst (gt), t);
}

Value
default_literal (Value v)
{
  if (!v.ok ())
    return v;
  if (v.type->kind == TK_INT_LIT)
    return Value (fold_convert (gcc_type (bt.int_), v.t), bt.int_);
  if (v.type->kind == TK_FLOAT_LIT)
    return Value (fold_convert (double_type_node, v.t), bt.f64);
  return v;
}

Value
rvalue (FnCtx &fc, Value v)
{
  (void) fc;
  v.lvalue = false;
  return v;
}

Value
heap_box (FnCtx &fc, Value v)
{
  tree gt = gcc_type (v.type);
  tree pt = build_pointer_type (gt);
  tree p = fc.tmp (pt);
  fc.add (build2 (MODIFY_EXPR, pt, p,
		  fold_convert (pt, build_alloc (TYPE_SIZE_UNIT (gt),
						 !type_contains_pointers
						   (v.type), gt))));
  fc.add (build2 (MODIFY_EXPR, gt, build_simple_mem_ref (p), v.t));
  return Value (p, ptr_to (v.type));
}

/* Whether the place T, a field of a packed struct say, is not aligned as
   what refers to one of its type takes it to be.  */

bool
unaligned_place_p (tree t)
{
  if (!handled_component_p (t) || TREE_CODE (t) == VIEW_CONVERT_EXPR)
    return false;
  tree type = TREE_TYPE (t);
  return TYPE_ALIGN (type) > BITS_PER_UNIT
	 && get_object_alignment (t) < TYPE_ALIGN (type);
}

/* What a call gets a reference to for the place V.  The payload of a sum, or
   the value of an option, may be replaced by one of another type while the
   call runs, through another reference to the sum, and what is not aligned
   cannot be referred to: in safe code the call gets a copy then, which
   WRITE_BACK stores after it, unless the sum holds something else by then.
   The copy is on the heap if the callee may keep the reference, KEPT.  */

Value
lend_place (FnCtx &fc, Value v, bool kept, bool write_back, location_t loc)
{
  if (flag_v_issue_compatible || fc.unsafe_depth > 0 || fc.discard || !v.ok ()
      || !v.lvalue || v.mut_opt || (!v.held_in && !unaligned_place_p (v.t)))
    return v;
  /* An immutable variable stays what it is.  */
  tree base = get_base_address (v.t);
  if (!write_back && !unaligned_place_p (v.t) && base && DECL_P (base)
      && !v.is_mut && !is_global_var (base))
    return v;
  if (write_back && fc.spawn_args)
    {
      stricter_rule (loc, Upstream::error, "a thread cannot change the value "
		     "that a sum type or an option holds, which may be "
		     "replaced meanwhile");
      return error_value ();
    }
  tree gt = gcc_type (v.type);
  tree at = build_aligned_type (gt, MIN (TYPE_ALIGN (gt),
					 get_object_alignment (v.t)));
  v_mark_addressable (v.t);
  tree home = save_to_tmp (fc, fold_convert (build_pointer_type (at),
					     build_fold_addr_expr (v.t)));
  tree cond = NULL_TREE;
  for (tree h = v.held_in; h && write_back; h = TREE_CHAIN (h))
    {
      tree tag = TREE_VALUE (h);
      tree same;
      if (POINTER_TYPE_P (TREE_TYPE (tag)))
	same = build2 (EQ_EXPR, boolean_type_node, unshare_expr (tag),
		       fold_convert (TREE_TYPE (tag), TREE_PURPOSE (h)));
      else
	{
	  v_mark_addressable (tag);
	  tree p = save_to_tmp (fc, build_fold_addr_expr (tag));
	  same = build2 (EQ_EXPR, boolean_type_node, build_simple_mem_ref (p),
			 fold_convert (TREE_TYPE (tag), TREE_PURPOSE (h)));
	}
      cond = cond ? build2 (TRUTH_ANDIF_EXPR, boolean_type_node, same, cond)
	     : same;
    }
  tree from = build_simple_mem_ref (home);
  Value r;
  if (kept || fc.spawn_args)
    r = deref (heap_box (fc, Value (fold_convert (gt, from), v.type)));
  else
    {
      tree tmp = fc.tmp (gt);
      v_mark_addressable (tmp);
      fc.add (build2 (MODIFY_EXPR, gt, tmp, from));
      r = Value (tmp, v.type);
    }
  r.lvalue = true;
  r.is_mut = v.is_mut;
  if (write_back)
    {
      tree store = build2 (MODIFY_EXPR, at, from, r.t);
      fc.after_call.push_back
	(cond ? build3 (COND_EXPR, void_type_node, cond, store,
			build_empty_stmt (loc)) : store);
    }
  return r;
}

tree
build_heap_copy (tree value)
{
  (void) value;
  gcc_unreachable ();
}

/* ---------------------------------------------------------------------
   Literals.  */

static Value
int_literal (const std::string &text, VType *expected, location_t loc)
{
  bool ok = true;
  widest_int w = 0;
  int base = 10;
  size_t i = 0;
  if (text.size () > 2 && text[0] == '0')
    {
      if (text[1] == 'x')
	base = 16, i = 2;
      else if (text[1] == 'b')
	base = 2, i = 2;
      else if (text[1] == 'o')
	base = 8, i = 2;
    }
  for (; i < text.size (); i++)
    {
      int d = hex_value (text[i]);
      if (d >= base)
	{
	  ok = false;
	  break;
	}
      w = w * base + d;
    }
  if (!ok)
    {
      error_at (loc, "invalid integer literal %qs", text.c_str ());
      return error_value ();
    }
  VType *e = unalias (expected);
  if (e && e->kind == TK_INT)
    return Value (wide_int_to_tree (gcc_type (e), w), expected);
  if (e && e->kind == TK_FLOAT)
    {
      REAL_VALUE_TYPE r;
      real_from_integer (&r, TYPE_MODE (gcc_type (e)), w, UNSIGNED);
      return Value (build_real (gcc_type (e), r), expected);
    }
  tree lt = wi::ltu_p (w, wi::lshift (widest_int (1), 63))
	    ? gcc_type (bt.i64) : gcc_type (bt.u64);
  if (!wi::ltu_p (w, wi::lshift (widest_int (1), 64)))
    lt = gcc_type (bt.u128);
  return Value (wide_int_to_tree (lt, w), bt.int_lit);
}

static Value
float_literal (const std::string &text, VType *expected)
{
  VType *e = unalias (expected);
  VType *t = (e && e->kind == TK_FLOAT) ? e : bt.float_lit;
  tree gt = (e && e->kind == TK_FLOAT) ? gcc_type (e) : double_type_node;
  REAL_VALUE_TYPE r;
  real_from_string (&r, text.c_str ());
  real_convert (&r, TYPE_MODE (gt), &r);
  return Value (build_real (gt, r), e && e->kind == TK_FLOAT ? expected : t);
}

static Value
char_literal (const std::string &bytes, VType *expected, location_t loc)
{
  int len = 0;
  unsigned cp = bytes.empty () ? 0
		: utf8_decode ((const unsigned char *) bytes.data (),
			       bytes.size (), &len);
  if (bytes.empty () || (size_t) len != bytes.size ())
    {
      /* Multiple escaped bytes that form one UTF-8 sequence.  */
      if (!bytes.empty ())
	{
	  int l2;
	  cp = utf8_decode ((const unsigned char *) bytes.data (),
			    bytes.size (), &l2);
	  if ((size_t) l2 != bytes.size ())
	    {
	      error_at (loc, "rune literal must contain exactly one "
			     "character");
	      return error_value ();
	    }
	}
    }
  VType *e = unalias (expected);
  if (e && e->kind == TK_INT && !e->is_rune && cp < (1u << (e->bits > 31 ? 31 : e->bits)))
    return Value (build_int_cst (gcc_type (e), cp), expected);
  return Value (build_int_cst (gcc_type (bt.rune), cp), bt.rune);
}

static Value
string_literal (Expr *e)
{
  if (e->str_kind == 'c')
    {
      /* C string literal: &u8, as with the official compiler.  */
      VType *t = ptr_to (bt.u8);
      return Value (fold_convert (gcc_type (t), make_string_cst (e->name)),
		    t);
    }
  return Value (build_v_string (e->name), bt.string);
}

void
v_mark_addressable (tree x)
{
  if (cfun)
    mark_addressable (x);
  else if (tree base = get_base_address (x))
    if (DECL_P (base))
      TREE_ADDRESSABLE (base) = 1;
}

/* Whether a value of type T holds a reference, as isreftype() tells with
   the official compiler: a pointer, a dynamic array, a map, a string, a
   channel, a function or an interface does, and so does an option, a
   fixed array, a sum or a struct that may hold one.  SEEN holds the
   structs already looked into.  */

static bool
type_is_reftype (VType *t, std::set<VType *> &seen)
{
  t = unalias (t);
  if (!t)
    return false;
  switch (t->kind)
    {
    case TK_PTR:
    case TK_VOIDPTR:
    case TK_NIL:
    case TK_ARRAY:
    case TK_MAP:
    case TK_STRING:
    case TK_CHAN:
    case TK_FN:
    case TK_IFACE:
      return true;
    case TK_OPTION:
    case TK_RESULT:
    case TK_FIXED:
      return t->elem && type_is_reftype (t->elem, seen);
    case TK_SUM:
      if (!seen.insert (t).second)
	return false;
      for (VType *v : sum_variants (t))
	if (type_is_reftype (v, seen))
	  return true;
      return false;
    case TK_STRUCT:
      if (!seen.insert (t).second)
	return false;
      resolve_struct (t);
      if (t->st)
	for (auto &f : t->st->fields)
	  if (f.type && type_is_reftype (f.type, seen))
	    return true;
      return false;
    default:
      return false;
    }
}

/* ---------------------------------------------------------------------
   Type relations and conversions.  */

static bool
same (VType *a, VType *b)
{
  return a == b;
}

/* Whether the code being lowered keeps C's rules for null pointers: that
   of a translated file or of a .c.v file.  */

bool
c_interop_code (FnCtx &fc)
{
  if (!fc.file)
    return false;
  if (fc.file->is_translated)
    return true;
  const std::string &p = fc.file->path;
  return p.size () >= 4 && p.compare (p.size () - 4, 4, ".c.v") == 0;
}

Expr *
strip_parens (Expr *e)
{
  while (e && e->kind == E_PAREN && e->a)
    e = e->a;
  return e;
}

/* Whether the literal E may be a null reference outside unsafe code: it
   is compared, or passed to a C function.  */

static bool
null_allowed (FnCtx &fc, Expr *e)
{
  return fc.unsafe_depth > 0 || c_interop_code (fc)
	 || std::find (fc.null_ok.begin (), fc.null_ok.end (), e)
	    != fc.null_ok.end ();
}

/* The type of the arithmetic of integers of the different types A and B in
   the official compiler, which takes any two: that of the wider one, where
   `int' is less than 32 bits wide, or that of the left one; or null for
   other operands.  */

static VType *
mixed_int_type (VType *a, VType *b)
{
  VType *ua = unalias (a), *ub = unalias (b);
  if (ua == ub)
    return nullptr;
  auto rank = [] (VType *t) {
    if (t->kind != TK_INT || t->is_rune || t->is_char || t->bits > 64)
      return 0;
    return t == bt.int_ || t == bt.isize ? 3 : t->bits == 8 ? 1
	   : t->bits == 16 ? 2 : t->bits == 32 ? 4 : 5;
  };
  int ra = rank (ua), rb = rank (ub);
  return !ra || !rb ? nullptr : rb > ra ? ub : ua;
}

/* The type of arithmetic on A and B, whose common type is CT, as with the
   official compiler: that of two values of an alias is the alias, as is
   that of a float's alias with an integer on its right or an untyped one
   on its left, and any other is the type that the alias names.  */

static VType *
arith_type (const Value &a, const Value &b, VType *ct)
{
  VType *u = unalias (ct);
  if (ct == u || a.type == b.type
      || (u->kind != TK_INT && u->kind != TK_FLOAT))
    return ct;
  if (u->kind == TK_FLOAT)
    {
      const Value &o = ct == a.type ? b : a;
      VType *ot = unalias (o.type);
      if (ot->kind == TK_INT_LIT
	  || (ot->kind == TK_INT
	      && (ct == a.type
		  || (ot == bt.int_ && TREE_CODE (o.t) == INTEGER_CST))))
	return ct;
    }
  return u;
}

/* Whether X is an operation on numbers: the official compiler leaves the
   alias out of the type that it gives some uses of one.  Only one of two
   operands if INFIX.  */

static bool
arith_on_alias_p (Expr *x, bool infix)
{
  if (x->kind == E_INFIX)
    return x->op == T_PLUS || x->op == T_MINUS || x->op == T_STAR
	   || x->op == T_SLASH || x->op == T_PERCENT || x->op == T_AMP
	   || x->op == T_PIPE || x->op == T_CARET
	   || (!infix && (x->op == T_SHL || x->op == T_SHR));
  return !infix && (x->kind == E_PREFIX || x->kind == E_PAREN);
}

/* The type that the official compiler has for X, of type T, in typeof, as
   the value of a cast to a sum or an interface and as a type argument.  */

VType *
issue_arith_type (Expr *x, VType *t)
{
  if (!flag_v_issue_compatible || !x || !t || t->kind != TK_ALIAS
      || !arith_on_alias_p (x, false))
    return t;
  VType *u = unalias (t);
  return u->kind == TK_INT || u->kind == TK_FLOAT ? u : t;
}

VType *
common_type (VType *a, VType *b)
{
  VType *ua = unalias (a), *ub = unalias (b);
  if (a == b)
    return a;
  if (ua->kind == TK_INT_LIT && (ub->kind == TK_INT || ub->kind == TK_FLOAT
				 || ub->kind == TK_INT_LIT))
    return b;
  if (ub->kind == TK_INT_LIT && (ua->kind == TK_INT || ua->kind == TK_FLOAT))
    return a;
  if (ua->kind == TK_FLOAT_LIT && ub->kind == TK_FLOAT)
    return b;
  if (ub->kind == TK_FLOAT_LIT && ua->kind == TK_FLOAT)
    return a;
  if (ua->kind == TK_FLOAT_LIT && ub->kind == TK_INT_LIT)
    return a;
  if (ub->kind == TK_FLOAT_LIT && ua->kind == TK_INT_LIT)
    return b;
  if ((ua->kind == TK_FLOAT_LIT && ub->kind == TK_INT)
      || (ub->kind == TK_FLOAT_LIT && ua->kind == TK_INT))
    return bt.f64;
  /* As with the official compiler, a rune with an int or an integer of
     at most 32 bits is a rune, and with a wider one that one.  */
  if (ua->kind == TK_INT && ub->kind == TK_INT && ua->is_rune != ub->is_rune)
    {
      VType *o = ua->is_rune ? ub : ua;
      if (o == bt.int_ || o == bt.uint || o == bt.isize || o->bits <= 32)
	return ua->is_rune ? a : b;
      return ua->is_rune ? b : a;
    }
  if (ua->kind == TK_INT && ub->kind == TK_INT)
    {
      if (ua == ub)
	return a;
      if (ua->is_signed == ub->is_signed)
	{
	  if (ua->bits != ub->bits)
	    return ua->bits > ub->bits ? a : b;
	  /* int vs i64 and similar: prefer the fixed width type, and isize
	     to int, as the official V compiler does.  */
	  auto rank = [] (VType *x) {
	    if (x == bt.int_ || x == bt.uint || x->is_rune || x->is_char)
	      return 0;
	    return x == bt.isize ? 1 : 2;
	  };
	  return rank (ua) >= rank (ub) ? a : b;
	}
      VType *s = ua->is_signed ? a : b;
      VType *u = ua->is_signed ? b : a;
      if (unalias (s)->bits > unalias (u)->bits)
	return s;
      /* As V's documentation has it, a 128-bit operand takes a narrower
	 one, widened by its own sign: u128(0) + i64(-1) is a u128.  */
      if (unalias (u)->bits == 128 && unalias (s)->bits < 128)
	return u;
      return nullptr;
    }
  if (ua->kind == TK_FLOAT && ub->kind == TK_FLOAT)
    return ua->bits >= ub->bits ? a : b;
  if (ua->kind == TK_FLOAT && ub->kind == TK_INT)
    return a;
  if (ub->kind == TK_FLOAT && ua->kind == TK_INT)
    return b;
  if (ua == ub)
    return a;
  return nullptr;
}

bool
assignable (VType *from, VType *to, Value *v)
{
  (void) v;
  if (from == to)
    return true;
  VType *uf = unalias (from), *ut = unalias (to);
  if (uf == ut)
    return true;
  if (uf->kind == TK_INT_LIT && (ut->kind == TK_INT || ut->kind == TK_FLOAT))
    return true;
  if (uf->kind == TK_FLOAT_LIT && ut->kind == TK_FLOAT)
    return true;
  return false;
}

Value
wrap_option (FnCtx &fc, Value v, VType *opt, location_t loc)
{
  VType *ot = opt;
  tree gt = gcc_type (ot);
  vec<constructor_elt, va_gc> *ce = NULL;
  tree sf = find_field (gt, "state");
  CONSTRUCTOR_APPEND_ELT (ce, sf, build_int_cst (TREE_TYPE (sf), 0));
  VType *et = unalias (ot)->elem;
  if (unalias (et)->kind != TK_VOID)
    {
      if (refuse_int_as_float (fc, v, et, loc, nullptr))
	return error_value ();
      Value c = convert_to (fc, v, et, loc);
      if (!c.ok ())
	return error_value ();
      CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "data"), c.t);
    }
  else if (v.t && TREE_SIDE_EFFECTS (v.t))
    fc.add (v.t);
  return Value (build_constructor (gt, ce), opt);
}

/* Whether V, given as CTX, is no value for OPT, an option or a result
   without a payload, as with the official compiler: it would be taken for a
   success, with whatever it says lost.  In a generic function, that compiler
   does not look.  */

static bool
no_payload_for_p (FnCtx &fc, VType *opt, const Value &v, const char *ctx)
{
  if (unalias (unalias (opt)->elem)->kind != TK_VOID || v.noreturn || !v.t)
    return false;
  if (unalias (v.type)->kind == TK_VOID)
    return fc.subst.empty () && ctx && strcmp (ctx, "return value") == 0;
  return fc.subst.empty () || !flag_v_issue_compatible;
}

Value
option_none (VType *opt)
{
  tree gt = gcc_type (opt);
  vec<constructor_elt, va_gc> *ce = NULL;
  tree sf = find_field (gt, "state");
  CONSTRUCTOR_APPEND_ELT (ce, sf, build_int_cst (TREE_TYPE (sf), 1));
  return Value (build_constructor (gt, ce), opt);
}

Value
result_error (FnCtx &fc, Value err, VType *res, location_t loc)
{
  tree gt = gcc_type (res);
  if (unalias (res)->kind == TK_OPTION)
    {
      /* An error returned from an option function: absence.  */
      if (err.t && TREE_SIDE_EFFECTS (err.t))
	fc.add (err.t);
      return option_none (res);
    }
  Value e = to_iface (fc, err, bt.ierror, loc);
  if (!e.ok ())
    return error_value ();
  vec<constructor_elt, va_gc> *ce = NULL;
  tree sf = find_field (gt, "state");
  CONSTRUCTOR_APPEND_ELT (ce, sf, build_int_cst (TREE_TYPE (sf), 2));
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "err"), e.t);
  return Value (build_constructor (gt, ce), res);
}

int
sum_variant_index (VType *sum, VType *t)
{
  const std::vector<VType *> &vs = sum_variants (unalias (sum));
  for (size_t i = 0; i < vs.size (); i++)
    if (vs[i] == t)
      return (int) i;
  for (size_t i = 0; i < vs.size (); i++)
    if (vs[i] && unalias (vs[i]) == unalias (t))
      return (int) i;
  return -1;
}

static tree
sum_payload_field (VType *sum, int idx)
{
  tree gt = gcc_type (sum);
  tree u = TREE_TYPE (find_field (gt, "_u"));
  char nm[32];
  snprintf (nm, sizeof nm, "_v%d", idx);
  return find_field (u, nm);
}

static tree
sum_payload (tree s, VType *sum, int idx)
{
  tree u = component (s, "_u");
  tree f = sum_payload_field (sum, idx);
  if (!f)
    return NULL_TREE;
  return build3 (COMPONENT_REF, TREE_TYPE (f), u, f, NULL_TREE);
}

static tree
sum_tag (tree s)
{
  return component (s, "_typ");
}

/* sum_payload and sum_tag, for the other parts of the front end.  */

tree
v_sum_payload (tree s, VType *sum, int idx)
{
  return sum_payload (s, sum, idx);
}

tree
v_sum_tag (tree s)
{
  return sum_tag (s);
}

Value
make_sum (VType *sum, int idx, tree payload)
{
  tree gt = gcc_type (sum);
  vec<constructor_elt, va_gc> *ce = NULL;
  tree tf = find_field (gt, "_typ");
  CONSTRUCTOR_APPEND_ELT (ce, tf, build_int_cst (TREE_TYPE (tf), idx));
  if (payload)
    {
      tree uf = find_field (gt, "_u");
      tree ut = TREE_TYPE (uf);
      tree pf = sum_payload_field (sum, idx);
      vec<constructor_elt, va_gc> *ue = NULL;
      CONSTRUCTOR_APPEND_ELT (ue, pf, payload);
      CONSTRUCTOR_APPEND_ELT (ce, uf, build_constructor (ut, ue));
    }
  return Value (build_constructor (gt, ce), sum);
}

/* Whether E is nil itself, or that in unsafe code.  */

static bool
nil_literal_p (Expr *e)
{
  e = e ? strip_parens (e) : nullptr;
  while (e && e->kind == E_UNSAFE && e->block && e->block->stmts.size () == 1
	 && e->block->stmts[0]->kind == S_EXPR && e->block->stmts[0]->expr)
    e = strip_parens (e->block->stmts[0]->expr);
  return e && e->kind == E_NIL;
}

/* Whether the nil V may become a T, or an option or a result of one, at LOC:
   a null reference, function or interface only in unsafe code, as V's
   documentation has it, where the official compiler only looks at the nil
   given where a reference is expected.  CTX is as for convert_to.  Returns
   false after reporting an error.  */

static bool
nil_converts (FnCtx &fc, const Value &v, VType *t, location_t loc,
	      const char *ctx)
{
  if (fc.discard || translated_code (fc))
    return true;
  VType *p = unalias (t);
  bool option = false;
  while ((p->kind == TK_OPTION || p->kind == TK_RESULT) && p->elem)
    {
      p = unalias (p->elem);
      option = true;
    }
  bool cast = ctx && strcmp (ctx, "conversion") == 0;
  bool is_unsafe = fc.unsafe_depth > 0 || v.unsafe_value;
  if (option && ctx && fc.subst.empty ()
      && (strcmp (ctx, "field default") == 0
	  ? p->kind == TK_PTR
	  : (strcmp (ctx, "assignment") == 0 || strcmp (ctx, "map value") == 0)
	    && (p->kind != TK_PTR || fc.unsafe_depth == 0)))
    {
      error_at (loc, "cannot assign %<nil%> to option value");
      return false;
    }
  /* The official compiler looks at no nil for a variant of a sum.  */
  bool literal = nil_literal_p (v.src)
		 && !(ctx && strcmp (ctx, "variant") == 0);
  switch (p->kind)
    {
    case TK_IFACE:
      /* An interface that holds nothing is written with a cast, or is the
	 value of a field.  */
      if (cast || (is_unsafe && ctx && strcmp (ctx, "field value") == 0))
	break;
      /* Fall through.  */
    case TK_CHAN:
    case TK_THREAD:
    case TK_MAP:
      if (p->kind == TK_MAP && cast)
	return true;
      error_at (loc, "cannot use %<voidptr%> as %qs%s%s", t->name.c_str (),
		ctx && !cast ? " in " : "", ctx && !cast ? ctx : "");
      return false;
    case TK_PTR:
    case TK_FN:
      break;
    default:
      return true;
    }
  if (is_unsafe || c_interop_code (fc)
      || (ctx && strcmp (ctx, "C argument") == 0))
    return true;
  return !unsafe_rule (fc, loc, p->kind == TK_PTR && !option && literal
				? unless_generic (fc, Upstream::error)
				: Upstream::none,
		       "%<nil%> is only allowed in %<unsafe%> code");
}

Value
to_sum (FnCtx &fc, Value v, VType *sum, location_t loc)
{
  VType *us = unalias (sum);
  if (unalias (v.type) == us)
    return Value (v.t, sum);
  int idx = sum_variant_index (us, v.type);
  if (idx < 0 && v.type->kind == TK_INT_LIT)
    {
      idx = sum_variant_index (us, bt.int_);
      if (idx >= 0)
	v = convert_to (fc, v, bt.int_, loc);
    }
  if (idx < 0 && v.type->kind == TK_FLOAT_LIT)
    {
      idx = sum_variant_index (us, bt.f64);
      if (idx >= 0)
	v = convert_to (fc, v, bt.f64, loc);
    }
  /* `unsafe { nil }` of a sum with one variant that is a pointer: that
     variant, null, as with the official compiler.  */
  if (idx < 0 && unalias (v.type)->kind == TK_NIL)
    {
      const std::vector<VType *> &vs = sum_variants (us);
      int ptr = -1, n = 0;
      for (size_t i = 0; i < vs.size (); i++)
	if (vs[i] && (unalias (vs[i])->kind == TK_PTR
		      || unalias (vs[i])->kind == TK_VOIDPTR))
	  {
	    ptr = (int) i;
	    n++;
	  }
      if (n == 1 && !nil_converts (fc, v, vs[ptr], loc, "variant"))
	return error_value ();
      if (n == 1)
	return make_sum (sum, ptr, fold_convert (gcc_type (vs[ptr]),
						 null_pointer_node));
    }
  /* As with the official compiler, a reference to a variant gives the
     sum the value that it refers to.  */
  if (idx < 0 && unalias (v.type)->kind == TK_PTR
      && sum_variant_index (us, unalias (v.type)->elem) >= 0)
    return to_sum (fc, deref (v), sum, loc);
  if (idx < 0)
    {
      /* A variant which is itself a sum containing the type, that of a
	 literal by default.  */
      const std::vector<VType *> &vs = sum_variants (us);
      VType *lt = v.type->kind == TK_INT_LIT ? bt.int_
		  : v.type->kind == TK_FLOAT_LIT ? bt.f64 : v.type;
      for (size_t i = 0; i < vs.size (); i++)
	if (vs[i] && unalias (vs[i])->kind == TK_SUM
	    && sum_variant_index (unalias (vs[i]), lt) >= 0)
	  {
	    Value inner = to_sum (fc, v, vs[i], loc);
	    return make_sum (sum, (int) i, inner.t);
	  }
      /* An array whose elements a variant that is an array of an
	 interface or a sum takes, converted one by one, as with the
	 official compiler.  */
      for (size_t i = 0; i < vs.size (); i++)
	if (vs[i] && unalias (vs[i])->kind == TK_ARRAY
	    && elems_to_iface (v.type, unalias (vs[i])->elem))
	  {
	    Value arr = convert_to (fc, v, vs[i], loc);
	    if (!arr.ok ())
	      return error_value ();
	    return make_sum (sum, (int) i, arr.t);
	  }
      error_at (loc, "cannot use %qs as sum type %qs", v.type->name.c_str (),
		sum->name.c_str ());
      return error_value ();
    }
  VType *vt = sum_variants (us)[idx];
  Value c = convert_to (fc, v, vt, loc);
  if (!c.ok ())
    return error_value ();
  return make_sum (sum, idx, unalias (vt)->kind == TK_VOID ? NULL_TREE : c.t);
}

/* Whether the interface UI declares mutable fields.  */

static bool
iface_has_mut_fields (VType *ui)
{
  if (ui->kind != TK_IFACE || !ui->iface)
    return false;
  resolve_iface (ui);
  for (auto &f : ui->iface->fields)
    if (f.is_mut)
      return true;
  return false;
}

bool
may_back_iface (VType *t)
{
  static std::vector<VType *> ifaces;
  static bool listed = false;
  static std::map<VType *, bool> memo;
  if (!listed)
    {
      listed = true;
      for (Module *m : comp.module_order)
	for (auto &kv : m->types)
	  if (iface_has_mut_fields (unalias (kv.second)))
	    ifaces.push_back (unalias (kv.second));
    }
  if (ifaces.empty () || !t)
    return false;
  VType *u = unalias (t);
  if (u->kind != TK_STRUCT && u->kind != TK_FIXED)
    return false;
  auto it = memo.find (u);
  if (it != memo.end ())
    return it->second;
  memo[u] = false;
  bool r = false;
  if (u->kind == TK_FIXED)
    r = may_back_iface (u->elem);
  else
    {
      for (VType *i : ifaces)
	if (type_implements (t, i, nullptr, true))
	  {
	    r = true;
	    break;
	  }
      resolve_struct (u);
      if (!r && u->st)
	for (auto &f : u->st->fields)
	  if (may_back_iface (f.type))
	    {
	      r = true;
	      break;
	    }
    }
  memo[u] = r;
  return r;
}

/* Whether the interface value of UI made from V refers to V's storage,
   rather than to a copy of it: as with the official compiler, when the
   interface declares mutable fields, which are then those of the
   variable, the field or the element that it is made from, but not of a
   dereferenced reference, which is copied; what may not be modified is
   refused.  Storage that may be replaced by another type, the payload of
   a sum or a member of a union, and locals on the stack, which do not
   outlive their function, are copied too: the variables that may be
   referred to live on the heap (see may_back_iface).  */

/* Whether the value converted to an interface is an argument, which the
   interface holds a copy of where it may not be modified, as the official
   compiler accepts it (it then modifies the immutable value).  */
static bool iface_arg_copy = false;

/* Whether it is an argument that is `mut`, which the methods of the
   interface may change even where it does not say so, as with the official
   compiler.  */
bool iface_mut_arg = false;

/* What is cast to an interface only to call a method of it that reads it, which
   as V's documentation has it does not take a mutable value where the value is
   one that an interface holds.  */
Expr *iface_read_src;

static bool
iface_refers (const Value &v, VType *ui, location_t loc)
{
  if (!v.lvalue || v.sum_payload || v.union_member
      || (!flag_v_issue_compatible
	  && (v.held_in || unaligned_place_p (v.t))))
    return false;
  if (!iface_has_mut_fields (ui))
    {
      /* As with the official compiler, to a variable of a @[heap] struct; it
	 does so to an immutable one too.  */
      VType *u = unalias (v.type);
      Expr *x = v.src ? strip_parens (v.src) : nullptr;
      if (u->kind != TK_STRUCT || !u->st || !u->st->is_heap || !x
	  || x->kind != E_IDENT || (!v.is_mut && !flag_v_issue_compatible))
	return false;
      tree b = v.t;
      while (TREE_CODE (b) == COMPOUND_EXPR)
	b = TREE_OPERAND (b, 1);
      return TREE_CODE (b) == MEM_REF || TREE_CODE (b) == INDIRECT_REF;
    }
  Expr *s = v.src;
  while (s && s->kind == E_PAREN)
    s = s->a;
  if (!s || (s->kind == E_PREFIX && s->op == T_STAR))
    return false;
  Expr *root = s;
  while (root && (root->kind == E_PAREN || root->kind == E_SELECTOR
		  || root->kind == E_INDEX))
    root = root->a;
  if (!v.is_mut)
    {
      if (iface_arg_copy || (v.mut_ref && s == iface_read_src))
	return false;
      error_at (loc, "%qs is immutable, declare it with %<mut%> to make it "
		"mutable", root && root->kind == E_IDENT
			   ? root->name.c_str () : expr_to_string (s).c_str ());
      return false;
    }
  /* The variable that holds the storage, if it is in one.  */
  tree b = v.t;
  for (;;)
    {
      switch (TREE_CODE (b))
	{
	case COMPOUND_EXPR:
	  b = TREE_OPERAND (b, 1);
	  continue;
	case COMPONENT_REF:
	case ARRAY_REF:
	case VIEW_CONVERT_EXPR:
	case NOP_EXPR:
	case CONVERT_EXPR:
	case NON_LVALUE_EXPR:
	case SAVE_EXPR:
	  b = TREE_OPERAND (b, 0);
	  continue;
	case MEM_REF:
	case INDIRECT_REF:
	  if (TREE_CODE (TREE_OPERAND (b, 0)) == ADDR_EXPR)
	    {
	      b = TREE_OPERAND (TREE_OPERAND (b, 0), 0);
	      continue;
	    }
	  break;
	default:
	  break;
	}
      break;
    }
  return !((VAR_P (b) || TREE_CODE (b) == PARM_DECL
	    || TREE_CODE (b) == RESULT_DECL)
	   && !TREE_STATIC (b) && !DECL_EXTERNAL (b));
}

/* Whether E is `&x` of an immutable variable or a constant, or of a part of
   one that is in its storage.  */

static bool
refers_to_immutable_p (FnCtx &fc, Expr *e)
{
  e = strip_parens (e);
  if (!e || e->kind != E_PREFIX || e->op != T_AMP)
    return false;
  e = strip_parens (e->a);
  while (e && e->kind == E_SELECTOR)
    {
      Expr *a = strip_parens (e->a);
      if (a->kind == E_IDENT && !fc.lookup_var (a->name) && fc.file)
	{
	  FileScope &fs = file_scope (fc.file);
	  auto it = fs.aliases.find (a->name);
	  if (it != fs.aliases.end ())
	    return find_const (it->second, e->name) != nullptr;
	}
      VType *t = expr_type_quiet (fc, a);
      if (!t || unalias (t)->kind != TK_STRUCT)
	return false;
      e = a;
    }
  if (!e || e->kind != E_IDENT)
    return false;
  if (LocalVar *lv = fc.lookup_var (e->name))
    return !lv->is_mut && !lv->is_mut_param && !lv->is_shared && !lv->elem_ref
	   && !lv->captured && lv->type && unalias (lv->type)->kind != TK_PTR;
  return fc.mod && find_const (fc.mod, e->name);
}

tree
iface_holds_iface (tree o, VType *from, VType *iface)
{
  v_mark_addressable (o);
  /* What has all members of IFACE holds nothing else, also where the module of
     the type that it holds keeps them private.  */
  if (!flag_v_issue_compatible
      && type_implements (unalias (from), unalias (iface)))
    return build2 (NE_EXPR, boolean_type_node,
		   fold_convert (ptr_type_node, component (o, "_itab")),
		   null_pointer_node);
  return build_call_n (rt ("__v_iface_is"), 2, build_fold_addr_expr (o),
		       build_fold_addr_expr (typeinfo_decl
					     (unalias (iface))));
}

/* The value V of an interface type, FROM if known, as one of IFACE.  What
   FROM has all members of IFACE gives is no new use of what the module of the
   type that it holds keeps private.  */

tree
recast_iface (FnCtx &fc, tree v, VType *iface, VType *from)
{
  VType *ui = unalias (iface);
  tree src = save_to_tmp (fc, v);
  bool known = from && type_implements (unalias (from), ui);
  tree itab = build_call_n (rt (known ? "__v_iface_convert"
				: "__v_iface_cast"), 2,
			    build_fold_addr_expr (src),
			    build_fold_addr_expr (typeinfo_decl (ui)));
  tree gt = gcc_iface_type ();
  vec<constructor_elt, va_gc> *ce = NULL;
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "_object"),
			  component (src, "_object"));
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "_itab"), itab);
  v_mark_addressable (src);
  return build_constructor (gt, ce);
}

bool
nested_variant_path (VType *sum, VType *t, VariantPath &out)
{
  VType *us = unalias (sum);
  if (us->kind != TK_SUM || out.size () > 8)
    return false;
  int i = sum_variant_index (us, t);
  if (i >= 0)
    {
      out.push_back (std::make_pair (us, i));
      return true;
    }
  const std::vector<VType *> &vs = sum_variants (us);
  for (size_t k = 0; k < vs.size (); k++)
    if (vs[k] && unalias (vs[k])->kind == TK_SUM && unalias (vs[k]) != us)
      {
	out.push_back (std::make_pair (us, (int) k));
	if (nested_variant_path (vs[k], t, out))
	  return true;
	out.pop_back ();
      }
  return false;
}

tree
nested_variant_test (tree s, const VariantPath &path)
{
  tree cond = NULL_TREE;
  for (size_t k = 0; k < path.size (); k++)
    {
      tree c = build2 (EQ_EXPR, boolean_type_node, sum_tag (s),
		       build_int_cst (unsigned_type_node, path[k].second));
      cond = cond ? build2 (TRUTH_ANDIF_EXPR, boolean_type_node, cond, c) : c;
      if (k + 1 < path.size ())
	s = sum_payload (s, path[k].first, path[k].second);
    }
  return cond;
}

TypeKind
pointee_kind (VType *t)
{
  VType *u = unalias (t);
  while (u->kind == TK_PTR)
    u = unalias (u->elem);
  return u->kind;
}

Value
narrowed_sum (FnCtx &fc, Expr *e, VType *t, int *idx)
{
  std::string p;
  if (!t || is_error (t) || !expr_path (e, p))
    return Value ();
  const SmartCast *inner = fc.find_cast (p);
  if (!inner || unalias (inner->to)->kind != TK_IFACE)
    return Value ();
  VType *declared = nullptr;
  for (auto &sc : fc.scopes)
    for (auto &c : sc.casts)
      if (c.path == p && !declared)
	declared = c.from;
  if (!declared)
    return Value ();
  VType *du = unalias (declared);
  if (du->kind == TK_PTR)
    du = unalias (du->elem);
  if (du->kind != TK_SUM)
    return Value ();
  int i = sum_variant_index (du, t);
  if (i < 0)
    return Value ();
  std::string saved = fc.uncast_path;
  fc.uncast_path = p;
  Value u = lower_expr (fc, e);
  fc.uncast_path = saved;
  while (u.ok () && unalias (u.type)->kind == TK_PTR)
    u = deref (u);
  if (!u.ok () || unalias (u.type) != du)
    return Value ();
  *idx = i;
  return u;
}

/* Whether T, or a type that it is an alias of, declares str().  */

static bool
declares_str (VType *t)
{
  for (VType *cur = t; cur; cur = cur->elem)
    {
      auto it = cur->methods.find ("str");
      if (it != cur->methods.end () && it->second->decl
	  && it->second->decl->body)
	return true;
      if (cur->generic_of)
	{
	  FnInfo *f = find_method (cur, "str", nullptr);
	  if (f && f->decl && f->decl->body)
	    return true;
	}
      if (cur->kind != TK_ALIAS)
	break;
    }
  return false;
}

Value
lower_print_operand (FnCtx &fc, Expr *e)
{
  std::string p;
  /* The official compiler prints arithmetic that gives the type that an
     alias names as that alias, where the left operand is a variable or a
     field of it, and as signed where that one is.  */
  Expr *x = strip_parens (e);
  if (flag_v_issue_compatible && arith_on_alias_p (x, true))
    {
      Value v = lower_expr (fc, e);
      Expr *l = strip_parens (x->a), *root = l;
      while (root->kind == E_SELECTOR && root->a)
	root = strip_parens (root->a);
      if (!v.ok () || v.type->kind == TK_ALIAS || root->kind != E_IDENT
	  || !fc.lookup_var (root->name))
	return v;
      VType *lt = expr_type_quiet (fc, l);
      if (!lt || lt->kind != TK_ALIAS)
	return v;
      VType *lu = unalias (lt);
      if (lu == v.type)
	return Value (v.t, lt);
      if (lu->kind == TK_INT && lu->is_signed && v.type->kind == TK_INT
	  && !v.type->is_signed && v.type->bits <= 64)
	return Value (fold_convert (gcc_type (bt.i64),
				    fold_convert (signed_type_for
						  (TREE_TYPE (v.t)), v.t)),
		      bt.i64);
      return v;
    }
  if (!expr_path (e, p) || !fc.find_cast (p))
    return lower_expr (fc, e);
  {
    WholeValue whole (fc, e);
    if (whole.weak)
      return lower_expr (fc, e);
  }
  VType *declared = nullptr;
  for (auto &sc : fc.scopes)
    for (auto &c : sc.casts)
      if (c.path == p && !declared)
	declared = c.from;
  /* The official compiler takes the integer or bool that a reference to an
     alias of a sum refers to for a reference, which is null where that is
     zero; elsewhere, it reads what is there.  */
  LocalVar *rv = strip_parens (e)->kind == E_IDENT
		 ? fc.lookup_var (strip_parens (e)->name) : nullptr;
  VType *rt_ = rv && rv->type && !is_error (rv->type)
	       ? unalias (rv->type) : nullptr;
  if (flag_v_issue_compatible && rt_ && !fc.discard
      && rt_->kind == TK_PTR && rt_->elem->kind == TK_ALIAS
      && unalias (rt_->elem)->kind == TK_SUM)
    {
      /* The variable of a loop that changes the elements prints whole.  */
      if (rv->is_mut_param && !rv->is_param)
	{
	  std::string saved = fc.uncast_path;
	  fc.uncast_path = p;
	  Value whole = lower_expr (fc, e);
	  fc.uncast_path = saved;
	  while (whole.ok () && unalias (whole.type)->kind == TK_PTR)
	    whole = deref (whole);
	  return whole;
	}
      Value v = lower_expr (fc, e);
      if (!v.ok () || (unalias (v.type)->kind != TK_INT
		       && unalias (v.type)->kind != TK_BOOL))
	return v;
      v = Value (save_to_tmp (fc, v.t), v.type);
      Value s = to_string (fc, v, e->loc);
      if (!s.ok ())
	return s;
      return Value (build3 (COND_EXPR, gcc_string_type (),
			    build2 (EQ_EXPR, boolean_type_node, v.t,
				    build_zero_cst (TREE_TYPE (v.t))),
			    build_v_string ("&nil"), s.t), bt.string);
    }
  /* Of an alias of a sum, as with the official compiler: a sum itself
     prints what it holds.  */
  if (!declared || declared->kind != TK_ALIAS
      || unalias (declared)->kind != TK_SUM)
    return lower_expr (fc, e);
  std::string root = p.substr (0, p.find_first_of (".["));
  LocalVar *lv = fc.lookup_var (root);
  if (!declares_str (declared) && !(lv && lv->is_shared))
    return lower_expr (fc, e);
  std::string saved = fc.uncast_path;
  fc.uncast_path = p;
  Value u = lower_expr (fc, e);
  fc.uncast_path = saved;
  return u;
}

/* Whether an element of type ET, an interface or a sum, holds the array
   of type A as a whole: an interface that it implements, or a sum of
   which it is a variant.  */

bool
holds_whole (VType *a, VType *et)
{
  VType *ue = unalias (et);
  if (ue->kind == TK_SUM)
    return sum_variant_index (ue, a) >= 0;
  return type_implements (a, ue);
}

bool
elems_to_iface (VType *a, VType *iface)
{
  VType *au = unalias (a), *ui = unalias (iface);
  if ((au->kind != TK_ARRAY && au->kind != TK_FIXED)
      || (ui->kind != TK_IFACE && ui->kind != TK_SUM))
    return false;
  VType *e = au->elem, *eu = unalias (e);
  if (eu == ui || eu->kind == TK_VOID || eu->kind == TK_GENERIC)
    return false;
  /* An array of a variant of a sum, as with the official compiler.  */
  if (ui->kind == TK_SUM)
    return eu->kind != TK_SUM && sum_variant_index (ui, e) >= 0;
  if (eu->kind == TK_IFACE)
    return type_implements (eu, ui);
  if (eu->kind == TK_PTR)
    {
      e = eu->elem;
      if (unalias (e)->kind == TK_PTR)
	return false;
    }
  return type_implements (e, ui);
}

Value
to_iface (FnCtx &fc, Value v, VType *iface, location_t loc)
{
  VType *ui = unalias (iface);
  /* A literal holds its default type: Value(7) holds an int.  */
  if (v.type->kind == TK_INT_LIT || v.type->kind == TK_FLOAT_LIT)
    v = default_literal (v);
  VType *vt = unalias (v.type);
  if (vt == ui)
    return Value (v.t, iface);
  if (vt->kind == TK_VOID)
    {
      error_at (loc, "cannot use %qs as %qs", v.type->name.c_str (),
		iface->name.c_str ());
      return error_value ();
    }
  if (vt->kind == TK_NIL)
    {
      if (!nil_converts (fc, v, iface, loc, "conversion"))
	return error_value ();
      return Value (build_constructor (gcc_iface_type (), NULL), iface);
    }
  /* As with the official compiler, none is an IError: one of builtin's
     None__, whose message is empty.  */
  if (vt->kind == TK_NONE && ui == unalias (bt.ierror) && comp.builtin
      && comp.builtin->fns.count ("none_ierror"))
    {
      FnInfo *ne = comp.builtin->fns["none_ierror"];
      before_vinit_check_call (fc, ne, loc);
      return Value (build_call_n (get_fn_decl (ne), 0), iface);
    }
  /* A reference to an interface value stands for the value, as with the
     official compiler.  */
  if (vt->kind == TK_PTR && unalias (vt->elem)->kind == TK_IFACE)
    return to_iface (fc, Value (build_simple_mem_ref (v.t), vt->elem),
		     iface, loc);
  if (vt->kind == TK_IFACE)
    /* Interface to interface: look up a new method table at run time
       from the dynamic type.  */
    return Value (recast_iface (fc, v.t, ui, vt), iface);
  /* A reference to a reference holds what the inner one refers to, as
     with the official compiler.  */
  while (vt->kind == TK_PTR && unalias (vt->elem)->kind == TK_PTR)
    {
      v = deref (v);
      vt = unalias (v.type);
    }
  VType *concrete = vt;
  bool is_ptr = false;
  if (vt->kind == TK_PTR)
    {
      concrete = unalias (vt->elem);
      is_ptr = true;
    }
  /* Keep the declared (possibly alias) type for method lookup: an alias
     of a reference has its own methods and those of what it refers
     to.  */
  VType *decl_t = is_ptr ? v.type->kind == TK_PTR ? v.type->elem
			   : v.type->kind == TK_ALIAS ? v.type
			   : unalias (v.type)->elem
		  : v.type;
  std::string why;
  if (!type_implements (decl_t, ui, &why, iface_mut_arg))
    {
      error_at (loc, "%qs does not implement interface %qs: %s",
		decl_t->name.c_str (), iface->name.c_str (), why.c_str ());
      return error_value ();
    }
  (void) concrete;
  /* As with the official compiler, a struct literal of an alias is one
     of the struct that it names, which an interface holds when it
     implements the interface too: `Val(Null{})` for `NullAlias{}`.  */
  if (decl_t->kind == TK_ALIAS && !is_ptr && v.src
      && v.src->kind == E_STRUCT_INIT)
    {
      VType *base = unalias (decl_t);
      if (base->kind != TK_PTR && base->kind != TK_IFACE
	  && type_implements (base, ui, nullptr, iface_mut_arg))
	decl_t = base;
    }
  tree obj;
  /* What is immutable is as good as a copy of it, which the interface, or one
     that is made of it, may change: the official compiler changes a variable,
     and crashes for a constant.  */
  if (is_ptr && !flag_v_issue_compatible && fc.unsafe_depth == 0
      && refers_to_immutable_p (fc, v.src))
    obj = fold_convert (ptr_type_node, heap_box (fc, deref (v)).t);
  else if (is_ptr)
    obj = fold_convert (ptr_type_node, v.t);
  else if (iface_refers (v, ui, loc))
    obj = fold_convert (ptr_type_node, addr_of (fc, v));
  else
    {
      Value boxed = heap_box (fc, Value (v.t, decl_t));
      obj = fold_convert (ptr_type_node, boxed.t);
    }
  tree itab = build_fold_addr_expr (itab_decl (decl_t, ui,
					       flag_v_issue_compatible
					       && is_ptr));
  tree gt = gcc_iface_type ();
  vec<constructor_elt, va_gc> *ce = NULL;
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "_object"), obj);
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "_itab"),
			  fold_convert (ptr_type_node, itab));
  return Value (build_constructor (gt, ce), iface);
}

/* What the reference R refers to, for a parameter that is `mut` when MUT:
   its type, null for a voidptr, error_mark for no reference.  */

static VType *
referred_type (VType *r, bool mut)
{
  if (mut)
    return unalias (r);
  VType *u = unalias (r);
  if (u->kind == TK_VOIDPTR || u->kind == TK_NIL)
    return nullptr;
  if (u->kind == TK_PTR)
    return unalias (u->elem);
  return bt.err;
}

/* Whether a function of type A may be used as one of type B, as with the
   official compiler: the same parameters and result, where a parameter
   that is a reference, `mut` ones included, may stand for a voidptr and
   the other way round, and a result that is a reference for a voidptr.
   Sets *NEEDS_UNSAFE where A takes a reference to a type where B gives a
   voidptr, which A then reads as such a reference, and FN_REF_* in *REFS.  */

bool
fn_types_compatible (VType *a, VType *b, bool *needs_unsafe, int *refs)
{
  a = unalias (a);
  b = unalias (b);
  if (a == b)
    return true;
  if (a->kind != TK_FN || b->kind != TK_FN)
    return false;
  if (a->params.size () != b->params.size ())
    return false;
  /* FROM standing for TO: true when compatible, setting *NEEDS_UNSAFE
     where a voidptr becomes a reference to a type.  */
  auto ref_ok = [&] (VType *from, bool from_mut, VType *to, bool to_mut) {
    if (from_mut == to_mut && unalias (from) == unalias (to))
      return true;
    VType *rf = referred_type (from, from_mut);
    VType *rt = referred_type (to, to_mut);
    if (rf == bt.err || rt == bt.err)
      return false;
    if (refs && rf && rt && from_mut != to_mut)
      *refs |= from_mut ? FN_REF_CHANGES : FN_REF_READS;
    if (rf == rt)
      return true;
    if (rf && rt)
      {
	/* As with the official compiler, a reference to a voidptr and one
	   to a reference or a function: both refer to an address.  FROM
	   reading such an address that is a voidptr as a reference or a
	   function is what only unsafe code may do.  */
	auto address = [] (VType *x) {
	  return x->kind == TK_PTR || x->kind == TK_FN
		 || x->kind == TK_VOIDPTR;
	};
	if (rf->kind == TK_VOIDPTR && address (rt))
	  {
	    /* One that changes it may leave any address there.  */
	    if (from_mut)
	      *needs_unsafe = true;
	    return true;
	  }
	if (rt->kind == TK_VOIDPTR && address (rf))
	  {
	    *needs_unsafe = true;
	    return true;
	  }
	return false;
      }
    if (rf)
      *needs_unsafe = true;
    return true;
  };
  /* A's result stands for B's: a voidptr is no reference to a type.  */
  auto result_ok = [&] (VType *from, VType *to) {
    if (unalias (from) == unalias (to))
      return true;
    VType *rf = referred_type (from, false);
    VType *rt = referred_type (to, false);
    return rf != bt.err && rt != bt.err && (rf == rt || !rt);
  };
  for (size_t i = 0; i < a->params.size (); i++)
    {
      bool am = i < a->param_mut.size () && a->param_mut[i];
      bool bm = i < b->param_mut.size () && b->param_mut[i];
      /* A takes what B gives: A's parameter stands for B's.  */
      if (!ref_ok (a->params[i], am, b->params[i], bm))
	return false;
    }
  /* B's caller takes what A returns.  */
  return result_ok (a->ret, b->ret);
}

/* Whether the function V may be one of type TO, whose parameters differ from
   its own in REFS.  One that takes `mut` what it is given as a reference only
   to read, which may be a constant, is for unsafe code; the official compiler
   takes it.  */

static bool
fn_refs_ok (FnCtx &fc, const Value &v, VType *to, int refs, location_t loc)
{
  return !((refs & FN_REF_CHANGES) && fc.unsafe_depth == 0 && !v.unsafe_value
	   && !translated_code (fc)
	   && unsafe_rule (fc, loc, Upstream::none, "%qs may change what %qs "
			   "is given only to read, which is only allowed in "
			   "%<unsafe%> code", v.type->name.c_str (),
			   to->name.c_str ()));
}

/* The rank of the integer type X in the official V compiler's table of
   implicit integer widenings, or -1 for a type that it has none for.
   usize is uint.  */

static int
int_promotion_rank (VType *x)
{
  if (x == bt.isize)
    return 10;
  if (x == bt.int_)
    return 8;
  if (x == bt.uint)
    return 15;
  if (x->is_rune)
    return 22;
  if (x->is_char)
    return -1;
  switch (x->bits)
    {
    case 8: return x->is_signed ? 5 : 11;
    case 16: return x->is_signed ? 6 : 12;
    case 32: return x->is_signed ? 7 : 13;
    case 64: return x->is_signed ? 9 : 14;
    case 128: return x->is_signed ? 16 : 17;
    default: return -1;
    }
}

/* Whether the integer type F widens implicitly to the integer type T, as
   the official V compiler decides it for arguments of V functions and
   for the operands of infix expressions.  */

static bool
int_implicitly_widens (VType *f, VType *t)
{
  int actual = int_promotion_rank (f), expected = int_promotion_rank (t);
  if (actual < 0 || expected < 0)
    return false;
  int high = actual, low = expected;
  if (high < low)
    std::swap (high, low);
  int promoted;
  if (low >= 11)
    promoted = high;
  else if (low >= 5 && (high <= 10 || high == 22))
    promoted = low == 9 ? low : high;
  else if (high == 11 && low > 5)
    promoted = low;
  else if (high == 12 && low > 6)
    promoted = low;
  else if (high == 13 && low > 8)
    promoted = low;
  else if (high == 14 && low >= 9)
    promoted = low;
  else if (high == 15 && low >= 10)
    promoted = low;
  else
    promoted = -1;
  return promoted == expected;
}

/* Whether an argument of the integer type F passes as the integer type T
   to a V function, as the official V compiler decides it: where F widens
   to T, between int and i32, and between u8 and rune.  */

static bool
int_argument_promotes (VType *f, VType *t)
{
  if (f == t)
    return true;
  if ((f == bt.int_ || f == bt.i32) && (t == bt.int_ || t == bt.i32))
    return true;
  if ((f == bt.u8 && t->is_rune) || (f->is_rune && t == bt.u8))
    return true;
  return int_implicitly_widens (f, t);
}

/* Whether a number of type F is one of type T with the same value, where both
   are types of numbers.  */

bool
number_widens (VType *f, VType *t)
{
  f = unalias (f);
  t = unalias (t);
  if (f == t || !is_numeric (f) || !is_numeric (t))
    return true;
  if (f->kind == TK_INT && t->kind == TK_INT)
    return int_argument_promotes (f, t);
  return t->kind == TK_FLOAT && (f->kind == TK_INT || f->bits <= t->bits);
}

/* Whether the fixed array type F (or a reference to one) can be passed
   to a reference to the array type A, by borrowing its elements.  */

static bool
fixed_borrows_array (VType *f, VType *a)
{
  if (f->kind == TK_PTR && f->elem)
    f = unalias (f->elem);
  return f->kind == TK_FIXED && a->kind == TK_ARRAY && f->elem && a->elem
	 && unalias (f->elem) == unalias (a->elem);
}

/* Whether A and B are the same type under aliases, also in the elements
   of their arrays and fixed arrays: `[]Aa` and `[]Bb` of `type Aa = Bb`,
   which are laid out alike.  */

bool
alike_under_aliases (VType *a, VType *b)
{
  a = unalias (a);
  b = unalias (b);
  if (a == b)
    return true;
  return a && b && a->kind == b->kind
	 && (a->kind == TK_ARRAY || a->kind == TK_FIXED)
	 && a->len == b->len && a->elem && b->elem
	 && alike_under_aliases (a->elem, b->elem);
}

/* Whether a payload of type FROM converts to one of type TO, as a value
   would in the context CTX, found quietly.  Not to a reference, which
   would be one to a copy of the payload.  */

static bool
payload_converts (FnCtx &fc, VType *from, VType *to, const char *ctx)
{
  VType *uf = unalias (from), *ut = unalias (to);
  if ((ut->kind == TK_PTR || ut->kind == TK_VOIDPTR)
      && uf->kind != TK_PTR && uf->kind != TK_VOIDPTR)
    return false;
  return v_converts_quietly (fc, from, to, ctx);
}

/* Whether a value of type FROM converts to TO in the context CTX, found
   without diagnostics.  */

bool
v_converts_quietly (FnCtx &fc, VType *from, VType *to, const char *ctx)
{
  VType *uf = unalias (from), *ut = unalias (to);
  if (uf->kind == TK_VOID || ut->kind == TK_VOID || is_error (from)
      || is_error (to))
    return false;
  diagnostics::buffer quiet (*global_dc);
  diagnostics::buffer *saved_buf = global_dc->get_diagnostic_buffer ();
  global_dc->set_diagnostic_buffer (&quiet);
  fc.push_stmts ();
  bool saved_discard = fc.discard;
  fc.discard = true;
  Value r = convert_to (fc, Value (build_zero_cst (gcc_type (from)), from),
			to, UNKNOWN_LOCATION, ctx);
  fc.discard = saved_discard;
  fc.pop_stmts ();
  global_dc->clear_diagnostic_buffer (quiet);
  global_dc->set_diagnostic_buffer (saved_buf);
  return r.ok () && !is_error (r.type);
}

/* The option or the result V as TO, an option or a result of another
   payload type, to which its payload converts: as with the official
   compiler, the payload converted where V has one, and none or V's error
   otherwise.  */

static Value
convert_payload (FnCtx &fc, Value v, VType *to, location_t loc,
		 const char *ctx)
{
  VType *f = unalias (v.type), *t = unalias (to);
  tree gt = gcc_type (to);
  tree o = save_to_tmp (fc, v.t);
  tree res = fc.tmp (gt);
  fc.push_stmts ();
  Value pv = convert_to (fc, Value (opt_data (o), f->elem), t->elem, loc,
			 ctx);
  Value w = pv.ok () ? wrap_option (fc, pv, to, loc) : pv;
  if (w.ok ())
    fc.add (build2 (MODIFY_EXPR, gt, res, w.t));
  tree some = fc.pop_stmts ();
  if (!w.ok ())
    return error_value ();
  tree other;
  if (t->kind == TK_OPTION)
    other = build2 (MODIFY_EXPR, gt, res, option_none (to).t);
  else
    {
      vec<constructor_elt, va_gc> *ce = NULL;
      tree sf = find_field (gt, "state");
      CONSTRUCTOR_APPEND_ELT (ce, sf, fold_convert (TREE_TYPE (sf),
						    opt_state (o)));
      CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "err"), res_err (o));
      other = build2 (MODIFY_EXPR, gt, res, build_constructor (gt, ce));
    }
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (EQ_EXPR, boolean_type_node, opt_state (o),
			  build_int_cst (TREE_TYPE (opt_state (o)), 0)),
		  some, other));
  return Value (res, to);
}

static bool array_cast_converts (VType *from, VType *to);
static Value convert_map_values (FnCtx &fc, const Value &v, VType *to,
				 location_t loc);

/* Whether A and B are anonymous structs or unions with the same fields, of
   the same types in the same order, which are the same type, as with the
   official compiler.  */

static bool
anon_structs_alike (VType *a, VType *b)
{
  if (a->kind != TK_STRUCT || b->kind != TK_STRUCT || !a->st || !b->st
      || (a->name != "struct" && a->name != "union") || a->name != b->name)
    return false;
  resolve_struct (a);
  resolve_struct (b);
  if (a->st->fields.size () != b->st->fields.size ()
      || a->st->is_union != b->st->is_union)
    return false;
  for (size_t i = 0; i < a->st->fields.size (); i++)
    if (a->st->fields[i].name != b->st->fields[i].name
	|| !a->st->fields[i].type || !b->st->fields[i].type
	|| unalias (a->st->fields[i].type) != unalias (b->st->fields[i].type))
      return false;
  return true;
}

/* Whether the elements of type FROM of an array or a map cast as they are
   to elements of type TO, laid out alike, as the official compiler allows:
   the same under aliases, also in the elements of arrays, or references
   and voidptrs, where *READS_REFS is set for reading something else as a
   reference to a type.  */

static bool
cast_elems_alike (VType *from, VType *to, bool *reads_refs)
{
  VType *f = unalias (from), *t = unalias (to);
  if (f == t)
    return true;
  if (!f || !t)
    return false;
  bool fp = f->kind == TK_PTR || f->kind == TK_VOIDPTR;
  bool tp = t->kind == TK_PTR || t->kind == TK_VOIDPTR;
  if (fp && tp)
    {
      if (t->kind == TK_PTR
	  && !(f->kind == TK_PTR && f->elem && t->elem
	       && alike_under_aliases (f->elem, t->elem)))
	*reads_refs = true;
      return true;
    }
  if (f->kind != t->kind || !f->elem || !t->elem)
    return false;
  if (f->kind == TK_ARRAY || f->kind == TK_FIXED)
    return f->len == t->len && cast_elems_alike (f->elem, t->elem, reads_refs);
  if (f->kind == TK_MAP)
    return f->elem2 && t->elem2
	   && cast_elems_alike (f->elem, t->elem, reads_refs)
	   && cast_elems_alike (f->elem2, t->elem2, reads_refs);
  return false;
}

/* The conversions of a translated file that C has: the scalars convert
   to one another, references and functions are bools, a voidptr is a
   function, pointers to bytes of any sign are pointers to chars, a C
   string literal fills an array of chars, and a fixed array decays to a
   reference to its first element.  */

static bool
c_conversion (FnCtx &fc, Value v, VType *to, Value &out)
{
  VType *f = unalias (v.type), *t = unalias (to);
  if (c_scalar (f) && c_scalar (t) && t->kind != TK_INT_LIT
      && t->kind != TK_FLOAT_LIT)
    {
      out = c_convert (fc, v, to);
      return true;
    }
  if (t->kind == TK_BOOL
      && (f->kind == TK_PTR || f->kind == TK_VOIDPTR || f->kind == TK_FN
	  || f->kind == TK_NIL))
    {
      out = Value (c_truth (fc, v).t, to);
      return true;
    }
  if (t->kind == TK_FN && f->kind == TK_VOIDPTR)
    {
      out = Value (fold_convert (gcc_type (to), v.t), to);
      return true;
    }
  auto bytes = [] (VType *x) {
    x = unalias (x);
    return x->kind == TK_INT && c_bits (x) == 8;
  };
  if (t->kind == TK_PTR && f->kind == TK_PTR)
    {
      VType *a = unalias (f->elem), *b = unalias (t->elem);
      while (a->kind == TK_PTR && b->kind == TK_PTR)
	{
	  a = unalias (a->elem);
	  b = unalias (b->elem);
	}
      if (a != b && bytes (a) && bytes (b))
	{
	  out = Value (fold_convert (gcc_type (to), v.t), to);
	  return true;
	}
    }
  tree s = v.t;
  STRIP_NOPS (s);
  if (f->kind == TK_PTR && TREE_CODE (s) == ADDR_EXPR
      && TREE_CODE (TREE_OPERAND (s, 0)) == STRING_CST)
    {
      tree str = TREE_OPERAND (s, 0);
      if (t->kind == TK_FIXED && bytes (t->elem))
	{
	  tree et = gcc_type (t->elem);
	  const char *p = TREE_STRING_POINTER (str);
	  long long n = TREE_STRING_LENGTH (str);
	  vec<constructor_elt, va_gc> *els = NULL;
	  for (long long i = 0; i < t->len; i++)
	    CONSTRUCTOR_APPEND_ELT (els, size_int (i),
				    build_int_cst (et, i < n
						   ? (unsigned char) p[i]
						   : 0));
	  out = Value (build_constructor (gcc_type (to), els), to);
	  return true;
	}
      if (t->kind == TK_PTR && unalias (t->elem)->kind == TK_FIXED
	  && bytes (unalias (t->elem)->elem))
	{
	  out = Value (fold_convert (gcc_type (to), v.t), to);
	  return true;
	}
    }
  if (t->kind == TK_PTR && f->kind == TK_FIXED && v.lvalue
      && (unalias (f->elem) == unalias (t->elem)
	  || (bytes (f->elem) && bytes (t->elem))))
    {
      out = Value (fold_convert (gcc_type (to), addr_of (fc, v)), to);
      return true;
    }
  return false;
}

/* Report V, an integer that would become a float of type TO by itself as
   CTX, or where there is no name for it, if the official compiler has it
   converted there only explicitly.  */

bool
refuse_int_as_float (FnCtx &fc, const Value &v, VType *to, location_t loc,
		     const char *ctx)
{
  if (!v.ok () || is_error (to) || !fc.subst.empty () || translated_code (fc))
    return false;
  VType *f = unalias (v.type), *t = unalias (to);
  if (t->kind != TK_FLOAT)
    return false;
  auto is = [&] (const char *s) { return ctx && strcmp (ctx, s) == 0; };
  bool no = false;
  if (f->kind == TK_FLOAT)
    no = is ("argument") && f->bits > t->bits && !TREE_CONSTANT (v.t);
  else if (f->kind == TK_INT && f->is_char)
    no = true;
  else if (f->kind == TK_INT)
    {
      bool wide = f == bt.i64 || f == bt.u64;
      bool constant = f == bt.int_ && TREE_CODE (v.t) == INTEGER_CST;
      no = is ("assignment") ? f != bt.int_ || (t != bt.f64 && !constant)
	   : is ("`or` block value") || is ("callback argument") ? !constant
	   : is ("argument") ? wide || f->is_rune || f == bt.uint
	   : is ("return value") ? wide
	   : is ("branch value") ? f->is_rune
	   : f->is_rune || f == bt.uint;
    }
  if (no)
    error_at (loc, "cannot use %qs as %qs%s%s; convert it explicitly",
	      v.type->name.c_str (), to->name.c_str (), ctx ? " in " : "",
	      ctx ? ctx : "");
  return no;
}

Value
convert_to (FnCtx &fc, Value v, VType *to, location_t loc, const char *ctx)
{
  if (!v.ok () || is_error (to))
    return error_value ();
  if (v.type == to)
    return v;
  if (ctx && strcmp (ctx, "conversion") != 0 && strcmp (ctx, "C argument") != 0
      && strcmp (ctx, "`as` cast") != 0
      && refuse_int_as_float (fc, v, to, loc, ctx))
    return error_value ();
  /* As with the official compiler, no value is an argument for a parameter
     that is a private interface of another module, or an option of one where
     it is a reference; a reference to such an interface, or a `mut` one, is a
     parameter all the same.  */
  if (ctx && strcmp (ctx, "argument") == 0)
    {
      VType *pi = unalias (to), *av = unalias (v.type);
      if (pi->kind == TK_OPTION && pi->elem && av->kind == TK_PTR)
	pi = unalias (pi->elem);
      if (pi->kind == TK_IFACE && av->kind != TK_IFACE && !iface_mut_arg
	  && pi->decl && !pi->decl->is_pub && pi->mod && fc.mod
	  && pi->mod != fc.mod
	  && !fc.mod->is_vlib && !fc.discard && !fc.implicit_call
	  && fc.subst.empty () && loc != UNKNOWN_LOCATION)
	{
	  error_at (loc, "%qs cannot implement private interface %<%s.%s%> of "
		    "other module", v.type->name.c_str (),
		    pi->mod->path.c_str (), pi->decl->name.c_str ());
	  return error_value ();
	}
    }
  VType *f = unalias (v.type);
  VType *t = unalias (to);
  tree gt = gcc_type (to);
  if (f != t && anon_structs_alike (f, t))
    {
      Value r (fold_build1 (VIEW_CONVERT_EXPR, gt, v.t), to);
      r.lvalue = v.lvalue;
      return r;
    }
  if (f == t)
    {
      Value r (v.t, to);
      r.lvalue = v.lvalue;
      r.is_mut = v.is_mut;
      r.mut_ref = v.mut_ref;
      return r;
    }
  if (translated_code (fc))
    {
      Value c;
      if (c_conversion (fc, v, to, c))
	return c;
    }
  if (f->kind == TK_NIL)
    {
      if (!nil_converts (fc, v, to, loc, ctx))
	return error_value ();
      /* What an option holds is converted next, and was checked here.  */
      VType *p = t;
      while ((p->kind == TK_OPTION || p->kind == TK_RESULT) && p->elem)
	p = unalias (p->elem);
      if (p != t && (p->kind == TK_PTR || p->kind == TK_FN
		     || p->kind == TK_IFACE))
	v.unsafe_value = true;
    }
  /* The official compiler passes the variable of a loop over a range for an
     integer of any type.  */
  if (flag_v_issue_compatible && ctx && strcmp (ctx, "argument") == 0
      && is_integer (f) && is_integer (t) && v.src
      && strip_parens (v.src)->kind == E_IDENT)
    if (LocalVar *rv = fc.lookup_var (strip_parens (v.src)->name))
      if (rv->is_range)
	return Value (fold_convert (gt, v.t), to);
  /* A reference to a result or an option of T, `&r`, is a result or an
     option of a reference to T: to what it holds, or its error or none,
     as with the official compiler.  */
  if (f->kind == TK_PTR && f->elem
      && (t->kind == TK_RESULT || t->kind == TK_OPTION)
      && unalias (f->elem)->kind == t->kind && unalias (f->elem)->elem
      && t->elem && unalias (t->elem)->kind == TK_PTR
      && unalias (unalias (t->elem)->elem)
	 == unalias (unalias (f->elem)->elem))
    {
      tree o = build_simple_mem_ref (save_to_tmp (fc, v.t));
      tree res = fc.tmp (gt);
      fc.push_stmts ();
      Value w = wrap_option (fc, Value (fold_convert (gcc_type (t->elem),
						     build_fold_addr_expr
						       (opt_data (o))),
					t->elem), to, loc);
      if (w.ok ())
	fc.add (build2 (MODIFY_EXPR, gt, res, w.t));
      tree some = fc.pop_stmts ();
      fc.push_stmts ();
      Value n = t->kind == TK_RESULT
		? result_error (fc, Value (res_err (o), bt.ierror), to, loc)
		: option_none (to);
      if (n.ok ())
	fc.add (build2 (MODIFY_EXPR, gt, res, n.t));
      tree none = fc.pop_stmts ();
      if (!w.ok () || !n.ok ())
	return error_value ();
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (EQ_EXPR, boolean_type_node, opt_state (o),
			      build_int_cst (TREE_TYPE (opt_state (o)), 0)),
		      some, none));
      return Value (res, to);
    }
  /* A mut parameter or receiver refers to the caller's value: it passes
     where a reference to it, or a voidptr, is expected, as with the
     official V compiler.  */
  if (v.mut_ref && v.lvalue
      && ((t->kind == TK_PTR && unalias (t->elem) == f)
	  || t->kind == TK_VOIDPTR))
    return Value (fold_convert (gt, addr_of (fc, v)), to);
  if (v.mut_ref && v.lvalue && t->kind == TK_PTR
      && unalias (t->elem)->kind == TK_IFACE)
    return convert_to (fc, Value (addr_of (fc, v), ptr_to (v.type)), to,
		       loc, ctx);
  /* As with the official compiler, a function call passes a struct, or a
     reference to one, where one of the structs that it embeds, maybe
     through others, or a reference to it, is expected.  */
  if (ctx && strcmp (ctx, "argument") == 0
      && (f->kind == TK_PTR) == (t->kind == TK_PTR))
    {
      VType *fs = f->kind == TK_PTR ? unalias (f->elem) : f;
      VType *ts = t->kind == TK_PTR ? unalias (t->elem) : t;
      std::vector<const FieldInfo *> path;
      std::function<bool (VType *, int)> find = [&] (VType *st, int depth) {
	if (!st || st->kind != TK_STRUCT || depth > 8)
	  return false;
	resolve_struct (st);
	complete_struct (st);
	for (auto &fi : st->st->fields)
	  if (fi.is_embed && fi.field)
	    {
	      path.push_back (&fi);
	      if (unalias (fi.type) == ts || find (unalias (fi.type), depth + 1))
		return true;
	      path.pop_back ();
	    }
	return false;
      };
      if (fs && ts && fs != ts && fs->kind == TK_STRUCT
	  && ts->kind == TK_STRUCT && find (fs, 0))
	{
	  Value member;
	  VType *on = fs;
	  for (const FieldInfo *fi : path)
	    {
	      if (on->st->is_union && !on->is_c)
		member.through_union = 1;
	      on = unalias (fi->type);
	    }
	  if (!union_read_ok (fc, member, loc))
	    return error_value ();
	  tree obj = f->kind == TK_PTR
		     ? build_simple_mem_ref (save_to_tmp (fc, v.t))
		     : v.lvalue ? v.t : save_to_tmp (fc, v.t);
	  for (const FieldInfo *fi : path)
	    obj = build3 (COMPONENT_REF, TREE_TYPE (fi->field), obj, fi->field,
			  NULL_TREE);
	  if (t->kind == TK_PTR)
	    return Value (fold_convert (gt, build_fold_addr_expr (obj)), to);
	  Value r (obj, to);
	  r.lvalue = true;
	  return r;
	}
    }
  /* Any array passes where the untyped `array' is expected.  */
  if (t->kind == TK_ARRAY && unalias (t->elem)->kind == TK_VOID
      && f->kind == TK_ARRAY)
    {
      tree e = v.t;
      if (TREE_TYPE (e) != gt)
	e = fold_build1 (VIEW_CONVERT_EXPR, gt, e);
      return Value (e, to);
    }
  /* The untyped `array', which what is made in unsafe code has, passes there
     for any array, and with the official compiler everywhere.  */
  if (f->kind == TK_ARRAY && unalias (f->elem)->kind == TK_VOID
      && t->kind == TK_ARRAY
      && (fc.unsafe_depth > 0 || v.unsafe_value || flag_v_issue_compatible))
    {
      tree e = v.t;
      if (TREE_TYPE (e) != gt)
	e = fold_build1 (VIEW_CONVERT_EXPR, gt, e);
      return Value (e, to);
    }
  /* A reference passes where a value is expected, but for a return
     value, and one among the values of branches or of an array or a map
     literal, as with the official V compiler, which does not look at the
     latter in generic functions.  */
  if (f->kind == TK_PTR && unalias (f->elem) == t && t->kind != TK_PTR
      && t->kind != TK_VOIDPTR && t->kind != TK_IFACE
      && !(ctx && strcmp (ctx, "return value") == 0)
      && !(ctx && fc.subst.empty ()
	   && (strcmp (ctx, "branch value") == 0
	       || strcmp (ctx, "array element") == 0
	       || strcmp (ctx, "map value") == 0)))
    {
      Value r (build_simple_mem_ref (v.t), to);
      r.lvalue = true;
      return r;
    }
  switch (t->kind)
    {
    case TK_INT:
      if (f->kind == TK_INT_LIT)
	return Value (fold_convert (gt, v.t), to);
      if (f->kind == TK_INT)
	{
	  /* As with the official V compiler: integers convert to char, and
	     char to other integer types, only explicitly, and V functions
	     take integer arguments of other types only where those promote
	     to the parameter's type; values otherwise convert to any
	     integer type.  */
	  if (f->is_char != t->is_char && !(f == bt.u8 && t->is_char))
	    break;
	  if (!t->is_char && ctx && strcmp (ctx, "argument") == 0
	      && !int_argument_promotes (f, t))
	    break;
	  return Value (fold_convert (gt, v.t), to);
	}
      break;
    case TK_FLOAT:
      if (f->kind == TK_INT_LIT || f->kind == TK_FLOAT_LIT
	  || f->kind == TK_FLOAT
	  || (f->kind == TK_INT && (!f->is_char || !fc.subst.empty ())))
	return Value (fold_convert (gt, v.t), to);
      break;
    case TK_BOOL:
      break;
    case TK_VOIDPTR:
      if (is_ptr_like (f) || f->kind == TK_NIL)
	return Value (fold_convert (gt, v.t), to);
      if (f->kind == TK_INT_LIT && integer_zerop (v.t))
	return Value (null_pointer_node, to);
      break;
    case TK_PTR:
      if (f->kind == TK_NIL)
	return Value (fold_convert (gt, v.t), to);
      if (f->kind == TK_VOIDPTR)
	{
	  /* As with the official V compiler, a voidptr is passed for a
	     reference to a reference only cast.  */
	  VType *te = unalias (t->elem);
	  if (ctx && strcmp (ctx, "argument") == 0 && te->kind == TK_PTR)
	    break;
	  /* It becomes a reference, which then points to anything, only in
	     unsafe code, as the value of an unsafe expression, as the
	     argument of a C function, or in code that keeps the rules of C.
	     The official compiler converts it anywhere.  */
	  if (!flag_v_issue_compatible && !v.unsafe_value
	      && fc.unsafe_depth == 0 && !translated_code (fc)
	      && !(ctx && strcmp (ctx, "C argument") == 0))
	    break;
	  return Value (fold_convert (gt, v.t), to);
	}
      /* A constant of a number passed to a reference parameter is passed
	 by a reference to a copy of it, as with the official compiler,
	 but not a literal.  */
      if (ctx && strcmp (ctx, "argument") == 0
	  && (f->kind == TK_INT_LIT || f->kind == TK_FLOAT_LIT) && v.src
	  && v.src->kind != E_INT && v.src->kind != E_FLOAT
	  && v.src->kind != E_PREFIX && v.src->kind != E_INFIX
	  && v.src->kind != E_PAREN && is_numeric (unalias (t->elem)))
	{
	  Value c = convert_to (fc, v, t->elem, loc, ctx);
	  if (!c.ok ())
	    return error_value ();
	  return Value (fold_convert (gt, heap_box (fc, c).t), to);
	}
      /* A fixed array passed to a reference to an array of its elements
	 is borrowed, as V's documentation has it: a header on the heap,
	 which the callee may keep, refers to its elements.  */
      if (VType *fx = f->kind == TK_FIXED ? f
		      : f->kind == TK_PTR && f->elem
			&& unalias (f->elem)->kind == TK_FIXED
		      ? unalias (f->elem) : nullptr)
      if (ctx && strcmp (ctx, "argument") == 0
	  && fixed_borrows_array (fx, unalias (t->elem)))
	{
	  /* A value without storage of its own gets a copy on the heap.  */
	  tree data = f->kind == TK_PTR ? v.t
		      : v.lvalue ? addr_of (fc, v) : heap_box (fc, v).t;
	  tree at_g = gcc_array_type ();
	  vec<constructor_elt, va_gc> *ce = NULL;
	  CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "data"),
				  fold_convert (ptr_type_node, data));
	  CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "len"),
				  isize_cst (fx->len));
	  CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "cap"),
				  isize_cst (fx->len));
	  CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "element_size"),
				  elem_size_tree (fx->elem));
	  Value hdr (build_constructor (at_g, ce), t->elem);
	  return Value (fold_convert (gt, heap_box (fc, hdr).t), to);
	}
      /* As with the official compiler, a value or a reference passed to
	 a reference to a reference of its type, or that an array literal
	 has for an element of that type, is passed through references to
	 it, each on the heap but the first of a value.  */
      if (ctx && (strcmp (ctx, "argument") == 0
		  || strcmp (ctx, "array element") == 0)
	  && f->kind != TK_NIL
	  && f->kind != TK_VOIDPTR && unalias (t->elem)->kind == TK_PTR)
	{
	  int fd = 0, td = 0;
	  VType *fb = f, *tb = t;
	  while (fb->kind == TK_PTR)
	    {
	      fb = unalias (fb->elem);
	      fd++;
	    }
	  while (tb->kind == TK_PTR)
	    {
	      tb = unalias (tb->elem);
	      td++;
	    }
	  if (fb == tb && fd < td && td >= 2 && fb->kind != TK_VOID)
	    {
	      Value cur = v;
	      for (int k = fd; k < td; k++)
		{
		  /* An element of an array may outlive what it is made of,
		     which is copied to the heap too.  */
		  tree p = k == fd && fd == 0 && v.lvalue
			   && strcmp (ctx, "argument") == 0
			   ? addr_of (fc, cur) : heap_box (fc, cur).t;
		  cur = Value (p, ptr_to (cur.type));
		}
	      return Value (fold_convert (gt, cur.t), to);
	    }
	}
      /* A value of an array literal where references to its type are
	 the elements is a reference to a copy of it on the heap, as with
	 the official compiler.  */
      if (ctx && strcmp (ctx, "array element") == 0
	  && f->kind != TK_PTR && f->kind != TK_VOIDPTR && f->kind != TK_NIL
	  && unalias (t->elem) == f)
	return Value (fold_convert (gt, heap_box (fc, v).t), to);
      /* A value passed to a reference parameter is passed by reference
	 (V decides how immutable arguments are passed), a struct, and as
	 with the official compiler, any other value too.  */
      if (ctx && (strcmp (ctx, "argument") == 0
		  || strcmp (ctx, "C argument") == 0)
	  && f->kind != TK_PTR && f->kind != TK_VOIDPTR && f->kind != TK_NIL
	  && unalias (t->elem) == f)
	{
	  tree p;
	  if (v.lvalue)
	    p = addr_of (fc, v);
	  else if (fc.arg_kept)
	    /* A value that the callee may keep a reference to lives on the
	       heap, as with the official compiler.  */
	    p = heap_box (fc, v).t;
	  else
	    {
	      tree tmp = fc.tmp (TREE_TYPE (v.t));
	      v_mark_addressable (tmp);
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, v.t));
	      p = build_fold_addr_expr (tmp);
	    }
	  return Value (fold_convert (gt, p), to);
	}
      if (f->kind == TK_PTR)
	{
	  VType *fe = unalias (f->elem), *te = unalias (t->elem);
	  /* A reference to a value passes where a reference to an
	     interface that it implements is expected as a reference to an
	     interface value that refers to it, as with the official V
	     compiler.  */
	  if (te->kind == TK_IFACE && fe->kind != TK_IFACE
	      && fe->kind != TK_VOID)
	    {
	      Value iv = to_iface (fc, v, t->elem, loc);
	      if (!iv.ok ())
		return error_value ();
	      return Value (fold_convert (gt, heap_box (fc, iv).t), to);
	    }
	  /* References to integers of the same width convert, and, in
	     unsafe code, of any width but char, as with the official V
	     compiler.  */
	  if (fe == te || te->kind == TK_VOID || fe->kind == TK_VOID
	      || (fe->kind == TK_INT && te->kind == TK_INT
		  && fe->bits == te->bits)
	      || (fc.unsafe_depth > 0 && fe->kind == TK_INT
		  && te->kind == TK_INT && !fe->is_char && !te->is_char)
	      || te->kind == TK_IFACE)
	    return Value (fold_convert (gt, v.t), to);
	  /* &Struct to &Embedded.  */
	}
      if (f->kind == TK_INT_LIT && integer_zerop (v.t))
	{
	  /* As with the official V compiler, a null reference is written
	     unsafe { nil }, outside unsafe code but for C functions.  */
	  if (v.null_const && !(ctx && strcmp (ctx, "C argument") == 0))
	    {
	      if (ctx && strcmp (ctx, "argument") == 0)
		error_at (loc, "literal argument cannot be passed as reference "
			  "parameter %qs", to->name.c_str ());
	      else if (ctx && strcmp (ctx, "field value") == 0)
		error_at (loc, "assigning %<0%> to a reference field is only "
			  "allowed in %<unsafe%> blocks");
	      else
		error_at (loc, "cannot use %<0%> as %qs outside %<unsafe%>, "
			  "use %<unsafe { nil }%>", to->name.c_str ());
	      return error_value ();
	    }
	  return Value (null_pointer_node, to);
	}
      /* What a smart cast narrows to an interface is a reference to it, as
	 V's documentation has it for other types.  */
      if (f->kind == TK_IFACE && unalias (t->elem) == f && v.src)
	{
	  std::string np;
	  const SmartCast *nc = expr_path (v.src, np) ? fc.find_cast (np)
						      : nullptr;
	  if (nc && nc->to && unalias (nc->to) == f && nc->from
	      && unalias (nc->from) != f
	      && unalias (nc->from)->kind == TK_IFACE)
	    return Value (fold_convert (gt, heap_box (fc, v).t), to);
	}
      /* A value passes where a reference to an interface that its type
	 implements is expected as a reference to a new interface value
	 that holds a copy of it, as with the official V compiler.  */
      if (unalias (t->elem)->kind == TK_IFACE && f->kind != TK_PTR
	  && f->kind != TK_VOIDPTR && f->kind != TK_NIL
	  && f->kind != TK_IFACE && f->kind != TK_VOID)
	{
	  Value iv = to_iface (fc, v, t->elem, loc);
	  if (!iv.ok ())
	    return error_value ();
	  return Value (fold_convert (gt, heap_box (fc, iv).t), to);
	}
      /* And where a reference to a reference to one is, through
	 references to it on the heap, as with the official compiler.  */
      {
	VType *it = t->elem;
	int td = 1;
	while (unalias (it)->kind == TK_PTR && unalias (it)->elem)
	  {
	    it = unalias (it)->elem;
	    td++;
	  }
	if (td >= 2 && unalias (it)->kind == TK_IFACE && f->kind != TK_PTR
	    && f->kind != TK_VOIDPTR && f->kind != TK_NIL
	    && f->kind != TK_IFACE && f->kind != TK_VOID)
	  {
	    Value cur = to_iface (fc, v, it, loc);
	    if (!cur.ok ())
	      return error_value ();
	    for (int k = 0; k < td; k++)
	      cur = Value (heap_box (fc, cur).t, ptr_to (cur.type));
	    return Value (fold_convert (gt, cur.t), to);
	  }
      }
      if ((f->kind == TK_FN || f->kind == TK_MAP || f->kind == TK_CHAN)
	  && fc.unsafe_depth > 0)
	return Value (fold_convert (gt, v.t), to);
      break;
    case TK_FN:
      if (f->kind == TK_VOIDPTR && fc.unsafe_depth == 0 && !fc.discard
	  && !v.unsafe_value && !translated_code (fc)
	  && unsafe_rule (fc, loc, Upstream::none, "%qs may be no function: "
			  "using it as %qs is only allowed in %<unsafe%> "
			  "code", v.type->name.c_str (), to->name.c_str ()))
	return error_value ();
      if (f->kind == TK_NIL || f->kind == TK_VOIDPTR)
	return Value (fold_convert (gt, v.t), to);
      if (f->kind == TK_FN)
	{
	  bool needs_unsafe = false;
	  int refs = 0;
	  if (fn_types_compatible (f, t, &needs_unsafe, &refs)
	      /* As with the official compiler, a field holds no function with
		 a reference for a `mut` parameter, or the other way round,
		 where an argument may be one.  */
	      && !(refs && ctx && strcmp (ctx, "field value") == 0
		   && fc.subst.empty ()))
	    {
	      if (needs_unsafe && fc.unsafe_depth == 0 && !v.unsafe_value
		  && !translated_code (fc)
		  && unsafe_rule (fc, loc, Upstream::none,
				  "using %qs as %qs reads a voidptr as a "
				  "reference to a type, which is only "
				  "allowed in %<unsafe%> code",
				  v.type->name.c_str (), to->name.c_str ()))
		return error_value ();
	      if (!fn_refs_ok (fc, v, to, refs, loc))
		return error_value ();
	      return Value (fold_convert (gt, v.t), to);
	    }
	  /* The official compiler takes a method that has no parameters,
	     bound to a value, for a function of a voidptr, which the
	     method does not get.  */
	  if (flag_v_issue_compatible && f->params.empty ()
	      && t->params.size () == 1 && !t->variadic
	      && unalias (t->params[0])->kind == TK_VOIDPTR
	      && unalias (f->ret) == unalias (t->ret) && v.src
	      && strip_parens (v.src)->kind == E_SELECTOR)
	    return Value (fold_convert (gt, v.t), to);
	}
      break;
    case TK_MAP:
    case TK_CHAN:
    case TK_THREAD:
      if (f->kind == TK_NIL)
	return Value (fold_convert (gt, v.t), to);
      /* As with the official compiler, a channel of a type under another
	 alias is the same channel.  */
      if (t->kind == TK_CHAN && f->kind == TK_CHAN && f->elem && t->elem
	  && unalias (f->elem) == unalias (t->elem))
	return Value (fold_convert (gt, v.t), to);
      /* And so is a map of keys and values under other aliases, which it
	 lays out alike.  */
      if (t->kind == TK_MAP && f->kind == TK_MAP && f->elem && t->elem
	  && f->elem2 && t->elem2 && unalias (f->elem) == unalias (t->elem)
	  && unalias (f->elem2) == unalias (t->elem2))
	{
	  if (TYPE_MAIN_VARIANT (TREE_TYPE (v.t)) == TYPE_MAIN_VARIANT (gt))
	    return Value (v.t, to);
	  return Value (fold_build1 (VIEW_CONVERT_EXPR, gt, v.t), to);
	}
      /* As with the official compiler, a map of interfaces is given and
	 returned as one of an interface that they implement: a new map of
	 the values converted.  */
      if (t->kind == TK_MAP && f->kind == TK_MAP && f->elem && t->elem
	  && f->elem2 && t->elem2 && unalias (f->elem) == unalias (t->elem)
	  && unalias (f->elem2)->kind == TK_IFACE
	  && unalias (t->elem2)->kind == TK_IFACE && ctx
	  && (strcmp (ctx, "argument") == 0
	      || strcmp (ctx, "return value") == 0)
	  && type_implements (f->elem2, unalias (t->elem2)))
	return convert_map_values (fc, v, to, loc);
      break;
    case TK_OPTION:
      if (f->kind == TK_NONE)
	return option_none (to);
      /* As with the official compiler, the option that a `mut a ?T`
	 parameter is, is a ?&T that refers to the value of the caller.  */
      if (v.mut_opt && t->elem && unalias (t->elem)->kind == TK_PTR
	  && unalias (t->elem)->elem
	  && unalias (unalias (t->elem)->elem) == unalias (f->elem))
	{
	  tree p = mut_opt_payload (fc, v.mut_opt, v.type);
	  tree sf = find_field (gt, "state"), df = find_field (gt, "data");
	  vec<constructor_elt, va_gc> *ce = NULL;
	  CONSTRUCTOR_APPEND_ELT (ce, sf, fold_convert
				  (TREE_TYPE (sf),
				   build2 (EQ_EXPR, boolean_type_node, p,
					   build_zero_cst (TREE_TYPE (p)))));
	  CONSTRUCTOR_APPEND_ELT (ce, df, fold_convert (TREE_TYPE (df), p));
	  return Value (build_constructor (gt, ce), to);
	}
      /* The official compiler takes 0 for an option of a reference, which
	 then holds a null one.  */
      if (flag_v_issue_compatible && t->elem
	  && unalias (t->elem)->kind == TK_PTR)
	v.null_const = false;
      /* As with the official compiler, options of a type under another
	 alias, also that of the elements of arrays, are the same, as they
	 are laid out alike.  */
      if (f->kind == TK_OPTION && f->elem && t->elem
	  && alike_under_aliases (f->elem, t->elem))
	{
	  tree ft_ = TREE_TYPE (v.t);
	  if (TYPE_MAIN_VARIANT (ft_) == TYPE_MAIN_VARIANT (gt))
	    return Value (v.t, to);
	  return Value (fold_build1 (VIEW_CONVERT_EXPR, gt, v.t), to);
	}
      /* So are options of functions of compatible types, which hold a
	 function pointer alike.  */
      if (f->kind == TK_OPTION && f->elem && t->elem
	  && unalias (f->elem)->kind == TK_FN
	  && unalias (t->elem)->kind == TK_FN)
	{
	  bool needs_unsafe = false;
	  int refs = 0;
	  if (fn_types_compatible (unalias (f->elem), unalias (t->elem),
				   &needs_unsafe, &refs))
	    {
	      if (!fn_refs_ok (fc, v, to, refs, loc))
		return error_value ();
	      if (needs_unsafe && fc.unsafe_depth == 0 && !v.unsafe_value
		  && !translated_code (fc)
		  && unsafe_rule (fc, loc, Upstream::none,
				  "using %qs as %qs reads a voidptr as a "
				  "reference to a type, which is only "
				  "allowed in %<unsafe%> code",
				  v.type->name.c_str (), to->name.c_str ()))
		return error_value ();
	      return Value (fold_build1 (VIEW_CONVERT_EXPR, gt, v.t), to);
	    }
	}
      /* An option that is a variant of the sum of an option is that
	 variant, as with the official compiler, also where it is none.  */
      if (f->kind == TK_OPTION && t->elem && unalias (t->elem)->kind == TK_SUM
	  && sum_variant_index (unalias (t->elem), v.type) >= 0)
	return wrap_option (fc, v, to, loc);
      /* An option of a variant of a sum, or of a type that implements an
	 interface, is an option of the sum or the interface, as with the
	 official compiler.  */
      if (f->kind == TK_OPTION && f->elem && t->elem
	  && ((unalias (t->elem)->kind == TK_SUM
	       && sum_variant_index (unalias (t->elem), f->elem) >= 0)
	      || (unalias (t->elem)->kind == TK_IFACE
		  && unalias (f->elem)->kind != TK_IFACE
		  && type_implements (f->elem, unalias (t->elem)))))
	{
	  tree o = save_to_tmp (fc, v.t);
	  tree res = fc.tmp (gt);
	  fc.push_stmts ();
	  Value pv = convert_to (fc, Value (opt_data (o), f->elem), to, loc,
				 ctx);
	  if (pv.ok ())
	    fc.add (build2 (MODIFY_EXPR, gt, res, pv.t));
	  tree some = fc.pop_stmts ();
	  if (!pv.ok ())
	    return error_value ();
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (EQ_EXPR, boolean_type_node, opt_state (o),
				  build_int_cst (unsigned_char_type_node, 0)),
			  some,
			  build2 (MODIFY_EXPR, gt, res, option_none (to).t)));
	  return Value (res, to);
	}
      /* And so is an option of any payload type that converts to that of
	 TO, as with the official compiler: `?[2]int` as `?[]int`.  */
      if (f->kind == TK_OPTION && f->elem && t->elem
	  && payload_converts (fc, f->elem, t->elem, ctx))
	return convert_payload (fc, v, to, loc, ctx);
      if (f->kind == TK_OPTION)
	break;
      /* A value passed to an option of a reference to it is passed by
	 reference, as with the official compiler.  */
      if (ctx && strcmp (ctx, "argument") == 0 && t->elem
	  && unalias (t->elem)->kind == TK_PTR && unalias (t->elem)->elem
	  && (unalias (unalias (t->elem)->elem) == f
	      || fixed_borrows_array (f, unalias (unalias (t->elem)->elem))))
	{
	  Value r = convert_to (fc, v, t->elem, loc, ctx);
	  if (!r.ok ())
	    return r;
	  return wrap_option (fc, r, to, loc);
	}
      /* An IError is a payload where the payload can hold it, as with
	 the official compiler: a sum with IError as a variant, or an
	 interface that it implements.  */
      if (f->kind == TK_IFACE && f == unalias (bt.ierror)
	  && unalias (t->elem) != f
	  && !(unalias (t->elem)->kind == TK_SUM
	       && sum_variant_index (unalias (t->elem), f) >= 0)
	  && !(unalias (t->elem)->kind == TK_IFACE
	       && type_implements (f, unalias (t->elem))))
	{
	  /* But an option has no error to say, as V's documentation has it:
	     the official compiler refuses it, but in generic functions.  */
	  if (!translated_code (fc)
	      && stricter_rule (loc, fc.subst.empty () ? Upstream::error
						       : Upstream::none,
				"cannot use an error as %qs, which holds none: "
				"return %<none%>, or a result, %<!%s%>",
				to->name.c_str (),
				unalias (t->elem)->kind == TK_VOID
				? "" : t->elem->name.c_str ()))
	    return error_value ();
	  return result_error (fc, v, to, loc);
	}
      if (no_payload_for_p (fc, to, v, ctx))
	break;
      return wrap_option (fc, v, to, loc);
    case TK_RESULT:
      if (f->kind == TK_RESULT && f->elem && t->elem
	  && alike_under_aliases (f->elem, t->elem))
	{
	  tree ft_ = TREE_TYPE (v.t);
	  if (TYPE_MAIN_VARIANT (ft_) == TYPE_MAIN_VARIANT (gt))
	    return Value (v.t, to);
	  return Value (fold_build1 (VIEW_CONVERT_EXPR, gt, v.t), to);
	}
      /* A result of a payload type that converts to that of TO, as with
	 the official compiler, as options do.  */
      if (f->kind == TK_RESULT && f->elem && t->elem
	  && payload_converts (fc, f->elem, t->elem, ctx))
	return convert_payload (fc, v, to, loc, ctx);
      if (f->kind == TK_RESULT)
	break;
      if (f->kind == TK_NONE)
	{
	  /* As with the official compiler, none assigned to a result, of a
	     global, makes it fail with the error that none is.  */
	  if (ctx && strcmp (ctx, "assignment") == 0 && bt.ierror)
	    {
	      Value e = to_iface (fc, v, bt.ierror, loc);
	      if (!e.ok ())
		return e;
	      return result_error (fc, e, to, loc);
	    }
	  /* `return none` in a result function: an empty error.  */
	  error_at (loc, "cannot return %<none%> from a function returning "
			 "a result; use %<error(...)%>");
	  return error_value ();
	}
      if (bt.ierror && unalias (t->elem) != unalias (bt.ierror)
	  && (f == unalias (bt.ierror)
	      || (f->kind != TK_IFACE && unalias (t->elem)->kind != TK_IFACE
		  /* With the methods of an alias too.  */
		  && type_implements (f->kind == TK_PTR ? f->elem : v.type,
				      unalias (bt.ierror))
		  && !assignable (f, unalias (t->elem))
		  /* As V's documentation has it, a reference to one is the
		     payload of a result of a voidptr, to which it is
		     assignable.  */
		  && !(f->kind == TK_PTR
		       && unalias (t->elem)->kind == TK_VOIDPTR))))
	return result_error (fc, v, to, loc);
      if (no_payload_for_p (fc, to, v, ctx))
	break;
      return wrap_option (fc, v, to, loc);
    case TK_IFACE:
      {
	/* As with the official compiler, an array that is given for an
	   interface with fields needs a cast.  */
	if (f->kind == TK_ARRAY && ctx && strcmp (ctx, "argument") == 0
	    && (resolve_iface (t), !t->iface->fields.empty ()))
	  {
	    error_at (loc, "%qs does not implement interface %qs without a "
		      "cast, %<%s(...)%>", v.type->name.c_str (),
		      to->name.c_str (), to->name.c_str ());
	    return error_value ();
	  }
	/* As with the official compiler, an interface is another one only
	   where it declares all that the other does.  */
	VType *fi = f->kind == TK_PTR && f->elem ? unalias (f->elem) : f;
	std::string why;
	if (fi->kind == TK_IFACE && fi != t && !type_implements (fi, t, &why))
	  {
	    error_at (loc, "%qs does not implement interface %qs: %s",
		      v.type->name.c_str (), to->name.c_str (), why.c_str ());
	    return error_value ();
	  }
	/* An immutable argument is held as a copy (see iface_refers).  */
	bool saved = iface_arg_copy;
	iface_arg_copy = ctx && !strcmp (ctx, "argument");
	Value r = to_iface (fc, v, to, loc);
	iface_arg_copy = saved;
	return r;
      }
    case TK_SUM:
      return to_sum (fc, v, to, loc);
    case TK_FIXED:
    case TK_ARRAY:
    case TK_STRUCT:
    case TK_STRING:
    case TK_ENUM:
    case TK_TUPLE:
      /* As with the official compiler, an array passes where an array of
	 interfaces that its elements implement is expected as a new array
	 of its elements converted to them.  */
      if (t->kind == TK_ARRAY && elems_to_iface (f, t->elem))
	return array_to_ifaces (fc, v, to, loc);
      /* So does an array of such arrays, as a new array of them
	 converted: `[][]Item` where a `[][]Named` is expected.  */
      if (t->kind == TK_ARRAY && f->kind == TK_ARRAY && f->elem
	  && unalias (f->elem)->kind == TK_ARRAY
	  && array_cast_converts (f, t))
	return array_to_ifaces (fc, v, to, loc);
      /* A fixed array passes where an array of its elements is expected,
	 as with the official compiler, as a copy of its elements.  */
      if (t->kind == TK_ARRAY && f->kind == TK_FIXED && ctx && t->elem
	  && f->elem && unalias (t->elem) == unalias (f->elem))
	{
	  tree addr = v.lvalue ? addr_of (fc, v)
		      : build_fold_addr_expr (save_to_tmp (fc, v.t));
	  if (!v.lvalue)
	    v_mark_addressable (TREE_OPERAND (addr, 0));
	  return Value (build_call_n (rt ("__v_array_from"), 4,
				      isize_cst (f->len),
				      elem_size_tree (f->elem),
				      fold_convert (ptr_type_node, addr),
				      build_int_cst (integer_type_node,
						     !type_contains_pointers
						       (f->elem))),
			to);
	}
      if (f->kind == TK_NIL && t->kind == TK_STRUCT && fc.unsafe_depth)
	return Value (build_constructor (gt, NULL), to);
      /* An array of elements under another alias is the same array, as
	 with the official compiler.  */
      if ((t->kind == TK_FIXED || t->kind == TK_ARRAY) && f->kind == t->kind
	  && f->len == t->len && f->elem && t->elem
	  && unalias (f->elem) == unalias (t->elem))
	{
	  Value r (TYPE_MAIN_VARIANT (TREE_TYPE (v.t)) == TYPE_MAIN_VARIANT (gt)
		   ? v.t : fold_build1 (VIEW_CONVERT_EXPR, gt, v.t), to);
	  r.lvalue = v.lvalue;
	  return r;
	}
      if (t->kind == TK_TUPLE && f->kind == TK_TUPLE
	  && t->elems.size () == f->elems.size ())
	{
	  /* Element-wise conversion of multiple values.  */
	  tree src = save_to_tmp (fc, v.t);
	  vec<constructor_elt, va_gc> *ce = NULL;
	  tree sf = TYPE_FIELDS (TREE_TYPE (src));
	  tree df = TYPE_FIELDS (gt);
	  for (size_t i = 0; i < t->elems.size ();
	       i++, sf = DECL_CHAIN (sf), df = DECL_CHAIN (df))
	    {
	      Value e (build3 (COMPONENT_REF, TREE_TYPE (sf), src, sf,
			       NULL_TREE), f->elems[i]);
	      e = convert_to (fc, e, t->elems[i], loc, ctx);
	      if (!e.ok ())
		return error_value ();
	      CONSTRUCTOR_APPEND_ELT (ce, df, e.t);
	    }
	  return Value (build_constructor (gt, ce), to);
	}
      break;
    default:
      break;
    }
  error_at (loc, "cannot use %qs as %qs%s%s", v.type->name.c_str (),
	    to->name.c_str (), ctx ? " in " : "", ctx ? ctx : "");
  return error_value ();
}

/* ---------------------------------------------------------------------
   Identifiers and selectors.  */

bool
expr_path (Expr *e, std::string &out)
{
  if (!e)
    return false;
  if (e->kind == E_IDENT)
    {
      out = e->name;
      return true;
    }
  if (e->kind == E_PAREN)
    return expr_path (e->a, out);
  if (e->kind == E_SELECTOR)
    {
      std::string base;
      if (!expr_path (e->a, base))
	return false;
      out = base + "." + e->name;
      return true;
    }
  if (e->kind == E_PREFIX && e->op == T_STAR)
    {
      std::string base;
      if (!expr_path (e->a, base))
	return false;
      out = "*" + base;
      return true;
    }
  /* obj.$(field.name) of a reflection loop, whose casts end with the
     branch of the iteration that narrows it.  */
  if (e->kind == E_COMPTIME_SELECTOR && e->a)
    {
      std::string base;
      if (!expr_path (e->a, base))
	return false;
      if (e->b && e->b->kind == E_SELECTOR && e->b->a
	  && e->b->a->kind == E_IDENT)
	out = base + ".$(" + e->b->a->name + "." + e->b->name + ")";
      else if (e->b && e->b->kind == E_STRING)
	out = base + "." + e->b->name;
      else if (!e->b && !e->name.empty ())
	out = base + ".$" + e->name;
      else
	return false;
      return true;
    }
  if (e->kind == E_INDEX && e->b && (e->b->kind == E_INT
				     || e->b->kind == E_IDENT))
    {
      std::string base;
      if (!expr_path (e->a, base))
	return false;
      out = base + "[" + e->b->name + "]";
      return true;
    }
  return false;
}

/* Where an expression first failed without an error.  */
static location_t silent_failure = UNKNOWN_LOCATION;

/* Whether IDX, at LOC, may be an index; report it if not.  */

static bool
index_type_ok (FnCtx &fc, const Value &idx, location_t loc)
{
  if (is_integer (idx.type)
      || (translated_code (fc) && (unalias (idx.type)->kind == TK_BOOL
				   || unalias (idx.type)->kind == TK_ENUM)))
    return true;
  error_at (loc, "an index must be an integer, not %qs",
	    idx.type->name.c_str ());
  return false;
}

/* PLACE, the part of a smart cast value that a read uses, after the check
   that the value still is what the cast relies on: COND, else a panic with
   MSG.  The code in the branch of the cast, or what it calls, may have
   replaced the value through a reference that the compiler cannot follow,
   so each read checks it.  */

static tree
rechecked (tree place, tree cond, const std::string &msg)
{
  tree p = build_call_n (rt ("__v_panic"), 1, build_v_string (msg));
  tree check = build3 (COND_EXPR, void_type_node, cond,
		       build_empty_stmt (UNKNOWN_LOCATION), p);
  v_mark_addressable (place);
  tree addr = build_fold_addr_expr (place);
  return build_simple_mem_ref (build2 (COMPOUND_EXPR, TREE_TYPE (addr),
				       check, addr));
}

/* Whether TI, the type information of what an interface holds, is that
   of CT, or of an alias of the type that CT is or names, or of the type
   that CT names: as with the official compiler, an interface holding a
   value of an alias is a value of the type that it names, and the other
   way round.  */

tree
iface_holds_type (tree ti, VType *ct)
{
  tree r = build2 (EQ_EXPR, boolean_type_node, ti,
		   fold_convert (ptr_type_node,
				 build_fold_addr_expr (typeinfo_decl (ct))));
  VType *u = deep_unalias (ct);
  if (u->kind != TK_IFACE && u->kind != TK_PTR && u->kind != TK_VOID)
    r = build2 (TRUTH_ORIF_EXPR, boolean_type_node, r,
		build2 (EQ_EXPR, boolean_type_node, typeinfo_base (ti),
			fold_convert (ptr_type_node,
				      build_fold_addr_expr
					(typeinfo_decl (u)))));
  return r;
}

Value
smartcast_value (FnCtx &fc, Value v, const SmartCast &c)
{
  VType *ut = unalias (v.type);
  if (ut->kind == TK_PTR && unalias (ut->elem)->kind != TK_STRUCT)
    {
      v = deref_place (v);
      ut = unalias (v.type);
    }
  if (ut->kind == TK_SUM && c.variant >= 0)
    {
      tree p = sum_payload (v.t, ut, c.variant);
      if (!p)
	return Value (build_empty_stmt (UNKNOWN_LOCATION), c.to);
      /* A place may be replaced; a temporary may not.  The official
	 compiler reads what is there.  */
      if (v.lvalue && !fc.discard && !flag_v_issue_compatible)
	p = rechecked (p, build2 (EQ_EXPR, boolean_type_node, sum_tag (v.t),
				  build_int_cst (unsigned_type_node,
						 c.variant)),
		       "smart cast to " + c.to->name + " no longer holds: "
		       "the value was replaced");
      Value r (p, c.to);
      r.lvalue = true;
      r.is_mut = v.is_mut;
      r.imm_field = v.imm_field;
      r.imm_owner = v.imm_owner;
      r.sum_payload = v.is_mut && v.lvalue;
      if (v.lvalue)
	r.held_in = tree_cons (build_int_cst (unsigned_type_node, c.variant),
			       sum_tag (v.t), v.held_in);
      return r;
    }
  if (ut->kind == TK_IFACE)
    {
      tree obj = component (v.lvalue ? v.t : save_to_tmp (fc, v.t),
			    "_object");
      VType *target = c.to;
      if (v.lvalue && !fc.discard && !flag_v_issue_compatible
	  && unalias (target)->kind != TK_IFACE)
	{
	  VType *ct = unalias (target)->kind == TK_PTR ? target->elem : target;
	  tree itab = component (v.t, "_itab");
	  tree ti = build_simple_mem_ref (fold_convert
					  (build_pointer_type (ptr_type_node),
					   itab));
	  tree cond = build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
			      build2 (NE_EXPR, boolean_type_node,
				      fold_convert (ptr_type_node, itab),
				      null_pointer_node),
			      iface_holds_type (ti, ct));
	  obj = rechecked (obj, cond, "smart cast to " + target->name
				      + " no longer holds: the value was "
				      "replaced");
	}
      if (unalias (target)->kind == TK_PTR)
	return Value (fold_convert (gcc_type (target), obj), target);
      if (unalias (target)->kind == TK_IFACE)
	{
	  Value r = to_iface (fc, v, target, UNKNOWN_LOCATION);
	  return r;
	}
      Value r (build_simple_mem_ref (fold_convert (build_pointer_type
						   (gcc_type (target)), obj)),
	       target);
      r.lvalue = true;
      /* As with the official compiler, `if mut x is T` lets code change it,
	 where X may be changed.  */
      r.is_mut = v.is_mut && c.is_mut;
      r.imm_field = v.imm_field;
      r.imm_owner = v.imm_owner;
      /* The object that the interface refers to.  */
      r.mut_ref = true;
      if (flag_v_issue_compatible && !fc.discard)
	r.held_itab = save_to_tmp (fc, fold_convert
					 (ptr_type_node,
					  component (v.lvalue ? v.t
						     : save_to_tmp (fc, v.t),
						     "_itab")));
      return r;
    }
  if (ut->kind == TK_OPTION && v.mut_opt)
    {
      tree p = mut_opt_payload (fc, v.mut_opt, v.type);
      tree d = build_simple_mem_ref (p);
      if (!fc.discard)
	d = rechecked (d, build2 (NE_EXPR, boolean_type_node, p,
				  build_zero_cst (TREE_TYPE (p))),
		       "an option narrowed to a value is none now");
      Value r (d, c.to);
      r.lvalue = true;
      r.is_mut = v.is_mut;
      return r;
    }
  if (ut->kind == TK_OPTION)
    {
      tree d = opt_data (v.lvalue ? v.t : save_to_tmp (fc, v.t));
      if (v.lvalue && !fc.discard)
	d = rechecked (d, build2 (EQ_EXPR, boolean_type_node, opt_state (v.t),
				  build_int_cst (unsigned_char_type_node, 0)),
		       "an option narrowed to a value is none now");
      Value r (d, c.to);
      r.lvalue = v.lvalue;
      r.is_mut = v.is_mut;
      if (v.lvalue)
	r.held_in = tree_cons (integer_zero_node, opt_state (v.t), v.held_in);
      return r;
    }
  return v;
}

static Value
apply_smartcast (FnCtx &fc, Expr *e, Value v)
{
  std::string path;
  if (!expr_path (e, path))
    return v;
  if (!fc.uncast_path.empty () && path == fc.uncast_path)
    return v;
  if (!fc.find_cast (path))
    return v;
  /* The casts of PATH nest, as in `if x is Iface1 { if x is Iface2 {`:
     each one narrows what the ones around it give, outermost first.  */
  for (auto &sc : fc.scopes)
    for (auto &c : sc.casts)
      {
	if (c.path != path)
	  continue;
	/* Through references, also to references.  */
	while (unalias (v.type) != unalias (c.from)
	       && unalias (v.type)->kind == TK_PTR
	       && unalias (unalias (v.type)->elem)->kind == TK_PTR
	       && pointee_kind (v.type) == unalias (c.from)->kind)
	  v = deref (v);
	if (unalias (v.type) != unalias (c.from)
	    && !(unalias (v.type)->kind == TK_PTR
		 && unalias (unalias (v.type)->elem) == unalias (c.from)))
	  continue;
	v = smartcast_value (fc, v, c);
	if (!v.ok ())
	  return v;
      }
  return v;
}

/* The shared NAME, if a lock block, or an operation on a shared map that
   locks it by itself, has locked it, or null.  */

static const LockedShared *
find_locked (FnCtx &fc, const std::string &name)
{
  for (auto it = fc.scopes.rbegin (); it != fc.scopes.rend (); ++it)
    {
      auto f = it->locked.find (name);
      if (f != it->locked.end ())
	return &f->second;
    }
  return nullptr;
}

/* The pointer to its value.  */

tree
locked_shared (FnCtx &fc, const std::string &name)
{
  const LockedShared *l = find_locked (fc, name);
  return l ? l->ptr : NULL_TREE;
}

/* The name of the shared value that the place X is in, or is, where a rlock
   block has locked it, which other threads may read then, or else an empty
   string.  */

std::string
read_locked_part (FnCtx &fc, Expr *x)
{
  for (x = strip_parens (x); x; x = strip_parens (x->a))
    {
      std::string name, plain;
      const LockedShared *l = shared_path (fc, x, name)
			      ? find_locked (fc, name) : nullptr;
      if (!l && expr_path (x, plain) && (l = find_locked (fc, plain)))
	name = plain;
      if (l)
	return l->read ? name : std::string ();
      if (x->kind != E_SELECTOR && x->kind != E_INDEX && x->kind != E_OR
	  && x->kind != E_CALL)
	break;
    }
  return std::string ();
}

/* As V's documentation has it, a shared struct, array or map, named N, is
   used only in a lock or rlock block, which the code is in if N is locked,
   but for the single operations on a map that lock it by themselves, and
   what unsafe code reads.  The official V compiler checks it only where a
   struct's field is written to (WRITE says that N may be), and where the
   value is passed to a function (see refuse_unlocked_read).  Returns false
   after reporting an error.  */

static bool
shared_use_ok (FnCtx &fc, const std::string &n, VType *t, location_t loc,
	       bool write)
{
  if (fc.discard || fc.type_only || fc.unlocked_place
      || locked_shared (fc, n))
    return true;
  VType *u = unalias (t);
  if (u->kind == TK_CHAN)
    return true;
  if (!write && (fc.unsafe_depth > 0 || fc.unsafe_fn))
    return true;
  Upstream up = write && (u->kind == TK_STRUCT || u->kind == TK_ARRAY)
		? Upstream::error : Upstream::none;
  if (u->kind == TK_MAP)
    return !stricter_rule (loc, up, "%qs is %<shared%> and needs an "
			   "explicit %<lock%> or %<rlock%> block here: only "
			   "single operations on a shared map lock it by "
			   "themselves", n.c_str ());
  return !stricter_rule (loc, up, "%qs is %<shared%> and needs an explicit "
			 "%<lock%> or %<rlock%> block", n.c_str ());
}

/* Whether a struct of the program has a shared field named NAME.  */

static bool
shared_field_name_p (const std::string &name)
{
  static std::set<std::string> names;
  static size_t indexed_types = (size_t) -1;
  size_t n = 0;
  for (Module *m : comp.module_order)
    n += m->types.size ();
  if (n != indexed_types)
    {
      names.clear ();
      std::vector<VType *> structs;
      for (Module *m : comp.module_order)
	for (auto &kv : m->types)
	  if (kv.second && kv.second->kind == TK_STRUCT && kv.second->st
	      && !kv.second->is_generic_template)
	    structs.push_back (kv.second);
      for (VType *t : structs)
	{
	  resolve_struct (t);
	  for (auto &f : t->st->fields)
	    if (f.type && unalias (f.type)->kind == TK_SHARED)
	      names.insert (f.name);
	}
      indexed_types = n;
    }
  return names.count (name) > 0;
}

static bool find_struct_field (VType *t, const std::string &name,
			       std::vector<const FieldInfo *> &path);

/* As expr_path, with the embedded structs that the fields that X selects
   are promoted from named, as in `app.Service.entries` for `app.entries`,
   so that a shared field has one name however it is written.  */

bool
shared_path (FnCtx &fc, Expr *x, std::string &out)
{
  x = strip_parens (x);
  if (!x || x->kind != E_SELECTOR)
    return expr_path (x, out);
  std::string base;
  if (!shared_path (fc, x->a, base))
    return false;
  VType *ot = expr_static_type (fc, x->a);
  while (ot && unalias (ot)->kind == TK_PTR)
    ot = unalias (ot)->elem;
  std::vector<const FieldInfo *> path;
  if (ot && find_struct_field (ot, x->name, path))
    for (size_t i = 0; i + 1 < path.size (); i++)
      base += "." + path[i]->name;
  out = base + "." + x->name;
  return true;
}

/* Whether the selector X is of a field that an embedded struct promotes,
   which the official compiler does not lock under that name.  */

bool
promoted_field_p (FnCtx &fc, Expr *x)
{
  x = strip_parens (x);
  std::string plain, whole;
  return x && x->kind == E_SELECTOR && expr_path (x, plain)
	 && shared_path (fc, x, whole)
	 && std::count (whole.begin (), whole.end (), '.')
	    != std::count (plain.begin (), plain.end (), '.');
}

/* Whether X is a shared map, or array (see below), that nothing has
   locked: a variable, a global, or a field of one.  Sets *BLK to its
   shared block pointer and *NAME to how lock blocks name it.  */

bool
unlocked_shared_map (FnCtx &fc, Expr *x, tree *blk, std::string *name,
		     bool *is_array)
{
  while (x && x->kind == E_PAREN)
    x = x->a;
  if (!x || (x->kind != E_IDENT && x->kind != E_SELECTOR)
      || (x->kind == E_SELECTOR && !shared_field_name_p (x->name)))
    return false;
  std::string path;
  if (!shared_path (fc, x, path) || path[0] == '*'
      || locked_shared (fc, path))
    return false;
  Expr *root = x;
  while (root->kind != E_IDENT)
    {
      if (root->kind != E_SELECTOR && root->kind != E_PAREN)
	return false;
      root = root->a;
    }
  LocalVar *rlv = fc.lookup_var (root->name);
  GlobalInfo *rg = rlv || !fc.mod ? nullptr : find_global (fc.mod, root->name);
  if (!rlv && !rg)
    return false;
  VType *t = nullptr;
  if (x->kind == E_IDENT)
    {
      if (rlv ? !rlv->is_shared : !rg->is_shared)
	return false;
      t = rlv ? rlv->type : rg->type->elem;
    }
  else
    {
      VType *ot = expr_static_type (fc, x->a);
      while (ot && unalias (ot)->kind == TK_PTR)
	ot = unalias (ot)->elem;
      /* Also one that an embedded struct promotes.  */
      std::vector<const FieldInfo *> fp;
      if (!ot || !find_struct_field (ot, x->name, fp)
	  || unalias (fp.back ()->type)->kind != TK_SHARED)
	return false;
      t = unalias (fp.back ()->type)->elem;
    }
  /* As with the official compiler, single operations on a shared array
     need no lock block either: they lock it by themselves too.  */
  if (!t || (unalias (t)->kind != TK_MAP && unalias (t)->kind != TK_ARRAY))
    return false;
  std::string n;
  if (!shared_block (fc, x, blk, &n))
    return false;
  *name = path;
  if (is_array)
    *is_array = unalias (t)->kind == TK_ARRAY;
  return true;
}

/* Whether X is a field of a shared struct that code may append to or take
   the address of without a lock: in the issue-compatible mode, as the
   official compiler does not check it, unless the field is shared.  */

static bool
unlocked_place_p (FnCtx &fc, Expr *x)
{
  if (!flag_v_issue_compatible || x->kind != E_SELECTOR || fc.discard)
    return false;
  tree blk;
  std::string name;
  fc.push_stmts ();
  bool shared_itself = unlocked_shared_map (fc, x, &blk, &name);
  fc.pop_stmts ();
  return !shared_itself;
}

/* The field F that the selector E reads, or with WRITE may write to, when
   it is shared: its value, which a lock block must have locked.  */

static Value
shared_field_value (FnCtx &fc, Expr *e, Value f, bool write)
{
  if (!f.ok () || unalias (f.type)->kind != TK_SHARED)
    return f;
  VType *et = unalias (f.type)->elem;
  std::string path;
  if (!shared_path (fc, e, path))
    path = e->kind == E_INDEX ? expr_to_string (e) : e->name;
  if (const LockedShared *l = find_locked (fc, path))
    {
      Value r (build_simple_mem_ref (l->ptr), et);
      r.lvalue = true;
      r.is_mut = !l->read;
      return r;
    }
  if (!shared_use_ok (fc, path, et, e->loc, write))
    return error_value ();
  Value r (component (build_simple_mem_ref (f.t), "val"), et);
  r.lvalue = true;
  r.is_mut = true;
  return r;
}

/* The shared map or array that the operation E reads when it is one of those
   that lock it by themselves, or null.  With ARRAY, also the operations that
   only arrays have, which sets *ARRAY, and *CHANGES for those that change a
   shared field: the official compiler lets code use these without a lock
   block, but then runs them without locking the array.  */

Expr *
self_locking_read (Expr *e, bool *array, bool *changes)
{
  if (array && e->kind == E_CALL && e->a && e->a->kind == E_SELECTOR
      && e->a->a)
    {
      static const char *const reads[] = {
	"contains", "first", "index", "last", "last_index", "reverse"
      };
      static const char *const writes[] = {
	"delete", "insert", "pop", "pop_left", "prepend", "sort",
	"sort_with_compare"
      };
      for (const char *n : reads)
	if (e->a->name == n)
	  {
	    *array = true;
	    return e->a->a;
	  }
      for (const char *n : writes)
	if (e->a->name == n && strip_parens (e->a->a)->kind == E_SELECTOR)
	  {
	    *array = *changes = true;
	    return e->a->a;
	  }
    }
  switch (e->kind)
    {
    case E_INDEX:
      return e->b && e->b->kind == E_RANGE ? nullptr : e->a;
    case E_INFIX:
      return e->op == K_IN || e->op == T_NOT_IN ? e->b : nullptr;
    case E_SELECTOR:
      return e->name == "len" ? e->a : nullptr;
    case E_CALL:
      if (e->a && e->a->kind == E_SELECTOR
	  && (e->a->name == "keys" || e->a->name == "values"
	      || e->a->name == "clone"))
	return e->a->a;
      return nullptr;
    case E_OR:
      return e->a && e->a->kind == E_INDEX ? e->a->a : nullptr;
    default:
      return nullptr;
    }
}

/* Whether X reads a shared value that nothing has locked, as the official
   compiler looks for it in arguments and receivers: a variable, a global or
   a field, or what indexes and selectors read of one, but for the reads of
   shared maps that lock them by themselves.  Sets NAME to how X names it.  */

static bool
unlocked_shared_read (FnCtx &fc, Expr *x, std::string &name)
{
  x = strip_parens (x);
  if (!x)
    return false;
  if (Expr *m = self_locking_read (x))
    {
      tree blk;
      std::string n;
      bool arr = false;
      fc.push_stmts ();
      bool self = unlocked_shared_map (fc, m, &blk, &n, &arr) && !arr;
      fc.pop_stmts ();
      if (self)
	return false;
    }
  if (x->kind == E_INDEX)
    return unlocked_shared_read (fc, x->a, name);
  if (x->kind == E_IDENT)
    {
      LocalVar *lv = fc.lookup_var (x->name);
      GlobalInfo *g = lv || !fc.mod ? nullptr : find_global (fc.mod, x->name);
      if (lv ? !lv->is_shared : !g || !g->is_shared)
	return false;
      if (locked_shared (fc, x->name)
	  || unalias (lv ? lv->type : g->type->elem)->kind == TK_CHAN)
	return false;
      name = x->name;
      return true;
    }
  if (x->kind != E_SELECTOR)
    return false;
  bool is_shared = false;
  if (shared_field_name_p (x->name))
    {
      VType *ot = expr_static_type (fc, x->a);
      while (ot && unalias (ot)->kind == TK_PTR)
	ot = unalias (ot)->elem;
      std::vector<const FieldInfo *> fp;
      is_shared = ot && find_struct_field (ot, x->name, fp)
		  && unalias (fp.back ()->type)->kind == TK_SHARED;
      std::string path;
      if (is_shared && shared_path (fc, x, path) && locked_shared (fc, path))
	return false;
    }
  if (unlocked_shared_read (fc, x->a, name))
    return true;
  if (is_shared)
    name = expr_to_string (x);
  return is_shared;
}

/* As with the official compiler, code that may read shared values without
   locking them, in the issue-compatible mode and in unsafe code, still
   locks what it passes to functions and calls methods on: an error for X,
   which is used as WHAT says.  */

bool
refuse_unlocked_read (FnCtx &fc, Expr *x, const char *what)
{
  std::string name;
  /* Elsewhere, only the single operations on shared arrays could be used
     there: what else reads a shared value needs a lock block anyway.  */
  auto array_op = [&] () {
    for (Expr *y = strip_parens (x); y && (y->kind == E_INDEX
					   || y->kind == E_SELECTOR
					   || y->kind == E_CALL);
	 y = y->a ? strip_parens (y->a) : nullptr)
      if (Expr *m = self_locking_read (y))
	{
	  tree blk;
	  std::string n;
	  bool arr = false;
	  fc.push_stmts ();
	  bool self = unlocked_shared_map (fc, m, &blk, &n, &arr) && arr;
	  fc.pop_stmts ();
	  if (self)
	    return true;
	}
    return false;
  };
  if (fc.discard || fc.type_only || x->is_shared
      || (!flag_v_issue_compatible && fc.unsafe_depth == 0
	  && !array_op ())
      || !unlocked_shared_read (fc, x, name))
    return false;
  error_at (x->loc, "%qs is %<shared%> and must be %<rlock%>ed or "
	    "%<lock%>ed to be %s", name.c_str (), what);
  return true;
}

Value
local_value (FnCtx &fc, LocalVar *lv)
{
  lv->used = true;
  if (lv->decl == error_mark_node || is_error (lv->type))
    return error_value ();
  if (lv->is_shared)
    {
      /* Inside lock blocks, shared variables refer to their value.  */
      if (const LockedShared *l = find_locked (fc, lv->name))
	{
	  Value r (build_simple_mem_ref (l->ptr), lv->type);
	  r.lvalue = true;
	  r.is_mut = !l->read;
	  return r;
	}
      /* Outside a lock: access the value (V requires locks; maps and
	 channels operations lock by themselves).  */
      tree blk = build_simple_mem_ref (lv->decl);
      Value r (component (blk, "val"), lv->type);
      r.lvalue = true;
      r.is_mut = true;
      return r;
    }
  if (lv->opt_ref)
    {
      Value r = mut_opt_read (fc, lv->decl, lv->type);
      r.is_mut = lv->is_mut;
      r.mut_ref = lv->is_mut_param || lv->captured_ref;
      return r;
    }
  if (lv->is_ref)
    {
      Value r (build_simple_mem_ref (lv->decl), lv->type);
      r.lvalue = true;
      r.is_mut = lv->is_mut;
      /* So is the capture of one by a closure, which refers to it.  */
      r.mut_ref = lv->is_mut_param || lv->captured_ref;
      r.ref_param = lv->ref_param;
      return r;
    }
  Value r (lv->decl, lv->type);
  r.lvalue = true;
  r.is_mut = lv->is_mut;
  r.ref_param = lv->ref_param;
  return r;
}

static FnInfo *
lookup_fn_in (Module *m, const std::string &name)
{
  if (!m)
    return nullptr;
  auto it = m->fns.find (name);
  return it == m->fns.end () ? nullptr : it->second;
}

/* Report a use of the field NAME of the struct T (or of what a reference T
   points to), where the field is public and deprecated.  */

void
report_field_deprecation (FnCtx &fc, VType *t, const std::string &name,
			  location_t loc)
{
  if (fc.discard || !t)
    return;
  VType *u = unalias (t);
  while (u && u->kind == TK_PTR)
    u = unalias (u->elem);
  if (!u || u->kind != TK_STRUCT || !u->st)
    return;
  for (auto &f : u->st->fields)
    if (f.name == name)
      {
	if (f.is_pub && f.attrs)
	  report_deprecation (loc, "field", name, *f.attrs);
	return;
      }
}

static Value
fn_value (FnCtx &fc, FnInfo *f, Expr *e, VType *expected = nullptr)
{
  if (f->is_generic && !f->generic_of)
    {
      /* The type arguments that the function type expected gives, as
	 with the official compiler: `apply(x, math.abs)`.  */
      std::vector<VType *> inferred_targs;
      if (e && e == fc.fn_value_arg && e->targs.empty () && expected
	  && unalias (expected)->kind == TK_FN && !f->recv)
	{
	  VType *ex = unalias (expected);
	  resolve_fn (f);
	  if (ex->params.size () == f->params.size ())
	    {
	      std::map<std::string, VType *> inferred;
	      for (size_t i = 0; i < f->params.size (); i++)
		unify (f->params[i], ex->params[i], inferred);
	      if (ex->ret)
		unify (f->ret, ex->ret, inferred);
	      for (auto &g : f->generic_params)
		{
		  auto it = inferred.find (g);
		  if (it == inferred.end ())
		    {
		      inferred_targs.clear ();
		      break;
		    }
		  inferred_targs.push_back (it->second);
		}
	    }
	}
      if (!inferred_targs.empty ())
	{
	  f = instantiate_fn (f, inferred_targs, e->loc);
	  if (!f)
	    return error_value ();
	}
      else if (e && !e->targs.empty ())
	{
	  std::vector<VType *> targs;
	  for (auto *t : e->targs)
	    targs.push_back (fc.resolve (t));
	  f = instantiate_fn (f, targs, e->loc);
	  if (!f)
	    return error_value ();
	}
      else
	{
	  error_at (e ? e->loc : UNKNOWN_LOCATION,
		    "generic function %qs used as a value needs type "
		    "arguments", f->name.c_str ());
	  return error_value ();
	}
    }
  resolve_fn (f);
  /* The official compiler does not mind a function that is private.  */
  if (e && !unsafe_fn_value_ok (fc, f, e->loc,
				f->recv && !f->is_static_method
				? Upstream::error : Upstream::none))
    return error_value ();
  std::vector<VType *> ps;
  std::vector<bool> muts;
  if (f->recv && !f->is_static_method)
    {
      /* An unbound method: the receiver, with its `mut` or `&`, is the
	 first parameter.  A mutable receiver is passed by reference, like
	 any `mut` parameter.  */
      if (f->recv_mut || f->recv_shared)
	{
	  ps.push_back (f->recv_shared ? shared_of (f->recv) : f->recv);
	  muts.push_back (!f->recv_shared);
	}
      else
	{
	  ps.push_back (f->recv_ptr ? ptr_to (f->recv) : f->recv);
	  muts.push_back (false);
	}
    }
  value_params (f, ps, muts);
  VType *ft = fn_type (ps, muts, f->ret, f->variadic, f->c_variadic);
  tree d = get_fn_decl (f);
  return Value (fold_convert (gcc_type (ft), build_fold_addr_expr (d)), ft);
}

Value lookup_module_member (FnCtx &fc, Module *m, Expr *e,
			    const std::string &name, VType *expected);

Value
lower_ident (FnCtx &fc, Expr *e, VType *expected)
{
  const std::string &n = e->name;
  if (LocalVar *lv = fc.lookup_var (n))
    {
      if (e == fc.ref_tail)
	{
	  Value r (lv->decl, ptr_to (lv->type));
	  r.is_mut = true;
	  return r;
	}
      /* A shared variable where a shared value is expected, as returned
	 from a function returning one, is its shared block, as with the
	 official compiler.  */
      if (lv->is_shared && expected)
	{
	  VType *w = unalias (expected);
	  if ((w->kind == TK_OPTION || w->kind == TK_RESULT) && w->elem)
	    w = unalias (w->elem);
	  if (w->kind == TK_SHARED && w->elem
	      && unalias (w->elem) == unalias (lv->type))
	    return Value (lv->decl, w);
	}
      if (lv->is_shared && !shared_use_ok (fc, n, lv->type, e->loc, false))
	return error_value ();
      return apply_smartcast (fc, e, local_value (fc, lv));
    }
  /* `$for a in T.attributes { println(a) }`.  */
  {
    auto it = fc.ct.find (n);
    if (it != fc.ct.end () && it->second.kind == "attr")
      return reflected_attribute (fc, it->second.attr, e->loc);
    if (it != fc.ct.end () && it->second.kind == "string")
      return Value (build_v_string (it->second.str), bt.string);
    if (it != fc.ct.end ())
      return reflected_value (fc, n, e->loc);
  }
  /* Constants.  */
  ConstInfo *c = find_const (fc.mod, n);
  if (!c && fc.file)
    {
      FileScope &fs = file_scope (fc.file);
      import_symbol (fs, n);
      auto it = fs.symbols.find (n);
      if (it != fs.symbols.end ())
	{
	  Value v = lookup_module_member (fc, it->second.first, e, n,
					  expected);
	  return v;
	}
    }
  if (!c && comp.builtin && fc.mod != comp.builtin)
    c = find_const (comp.builtin, n);
  if (c && c == fc.own_const && c->resolving)
    {
      Value v (c->var, c->own_type);
      v.lvalue = true;
      return v;
    }
  if (c)
    {
      resolve_const (c);
      if (is_error (c->type))
	return error_value ();
      before_vinit_check_const (fc, c, e->loc);
      if (c->folded)
	{
	  /* Re-type untyped literals with the expected type.  */
	  if (c->decl && (c->decl->value->kind == E_INT
			  || c->decl->value->kind == E_FLOAT)
	      && expected)
	    {
	      VType *ue = unalias (expected);
	      if (ue && (ue->kind == TK_INT || ue->kind == TK_FLOAT))
		return lower_expr (fc, c->decl->value, expected);
	    }
	  return Value (c->folded, c->type);
	}
      Value v (c->var, c->type);
      v.lvalue = true;
      return v;
    }
  /* Globals.  */
  if (fc.mod)
    if (GlobalInfo *g = find_global (fc.mod, n))
      {
	if (is_error (g->type))
	  return error_value ();
	before_vinit_check_global (fc, g, e->loc);
	if (!g->decl || !g->decl->is_const)
	  if (tree t = ctfe_forbid (fc, e->loc, "use the global variable "
						+ n))
	    fc.add (t);
	if (g->is_shared)
	  {
	    if (!shared_use_ok (fc, n, g->type->elem, e->loc, false))
	      return error_value ();
	    LocalVar tmp;
	    tmp.name = n;
	    tmp.decl = g->var;
	    tmp.type = g->type->elem;
	    tmp.is_shared = true;
	    return local_value (fc, &tmp);
	  }
	Value v (g->var, g->type);
	v.lvalue = true;
	v.is_mut = true;
	return apply_smartcast (fc, e, v);
      }
  /* With -fv-unscoped-globals, the globals of other modules are visible
     everywhere, as with the official V compiler.  */
  for (auto *m : comp.module_order)
    if (flag_v_unscoped_globals && m != fc.mod && m->globals.count (n))
      {
	GlobalInfo *g = find_global (m, n);
	if (g && !is_error (g->type))
	  {
	    before_vinit_check_global (fc, g, e->loc);
	    if (!g->decl || !g->decl->is_const)
	      if (tree t = ctfe_forbid (fc, e->loc, "use the global variable "
						    + n))
		fc.add (t);
	    Value v (g->var, g->type);
	    v.lvalue = true;
	    v.is_mut = true;
	    return v;
	  }
      }
  /* Globals of modules that no loaded module imports.  */
  if (flag_v_unscoped_globals && !lookup_fn_in (fc.mod, n))
    if (Module *m = load_module_declaring_global (n, e->loc))
      if (GlobalInfo *g = find_global (m, n))
	{
	  if (is_error (g->type))
	    return error_value ();
	  before_vinit_check_global (fc, g, e->loc);
	  if (!g->decl || !g->decl->is_const)
	    if (tree t = ctfe_forbid (fc, e->loc, "use the global variable "
						  + n))
	      fc.add (t);
	  Value v (g->var, g->type);
	  v.lvalue = true;
	  v.is_mut = true;
	  return v;
	}
  /* Functions as values.  */
  if (FnInfo *f = lookup_fn_in (fc.mod, n))
    return fn_value (fc, f, e, expected);
  if (comp.builtin)
    if (FnInfo *f = lookup_fn_in (comp.builtin, n))
      return fn_value (fc, f, e, expected);
  /* The functions that print, which as values take a string, as with the
     official compiler.  */
  if (n == "println" || n == "print" || n == "eprintln" || n == "eprint")
    {
      Expr *lit = parse_expr_string ("fn (s string) { " + n + "(s) }",
				     e->loc);
      if (lit && lit->kind == E_FN_LIT)
	{
	  lit->loc = e->loc;
	  lit->fn->loc = e->loc;
	  lit->fn->file = fc.file;
	  return lower_fn_lit (fc, lit, expected);
	}
    }
  /* Enum shorthand in disguise, types...  */
  VType *t = lookup_type_name ("", n, fc.tctx (), e->loc, true);
  if (t)
    {
      error_at (e->loc, "type %qs used as a value", t->name.c_str ());
      return error_value ();
    }
  error_at (e->loc, "undefined identifier %qs", n.c_str ());
  return error_value ();
}

Value
lookup_module_member (FnCtx &fc, Module *m, Expr *e, const std::string &name,
		      VType *expected)
{
  if (ConstInfo *c = find_const (m, name))
    {
      if (c->decl && !c->decl->is_pub && !may_use_private (fc, m))
	{
	  error_at (e->loc, "constant %qs is private",
		    (m->path + "." + name).c_str ());
	  return error_value ();
	}
      if (c->decl && !fc.discard)
	report_deprecation (e->loc, "const", m->path + "." + name,
			    c->decl->attrs);
      resolve_const (c);
      if (is_error (c->type))
	return error_value ();
      before_vinit_check_const (fc, c, e->loc);
      if (c->folded)
	{
	  if (c->decl && (c->decl->value->kind == E_INT
			  || c->decl->value->kind == E_FLOAT) && expected)
	    {
	      VType *ue = unalias (expected);
	      if (ue && (ue->kind == TK_INT || ue->kind == TK_FLOAT))
		{
		  FnCtx sub;
		  sub.mod = m;
		  sub.file = c->decl->file;
		  sub.push_scope ();
		  sub.push_stmts ();
		  return lower_expr (sub, c->decl->value, expected);
		}
	    }
	  return Value (c->folded, c->type);
	}
      Value v (c->var, c->type);
      v.lvalue = true;
      return v;
    }
  if (GlobalInfo *g = find_global (m, name))
    {
      if (m != fc.mod && g->decl && !g->decl->is_pub)
	{
	  error_at (e->loc, "global %qs is private",
		    (m->path + "." + name).c_str ());
	  return error_value ();
	}
      if (is_error (g->type))
	return error_value ();
      before_vinit_check_global (fc, g, e->loc);
      if (!g->decl || !g->decl->is_const)
	if (tree t = ctfe_forbid (fc, e->loc, "use the global variable "
					      + name))
	  fc.add (t);
      Value v (g->var, g->type);
      v.lvalue = true;
      v.is_mut = true;
      return v;
    }
  if (FnInfo *f = lookup_fn_in (m, name))
    return fn_value (fc, f, e, expected);
  error_at (e->loc, "module %qs has no member %qs", m->path.c_str (),
	    name.c_str ());
  return error_value ();
}

/* The member NAME of the type T, as in Type.name: an enum value, a static
   method or a method, or a sum type variant without payload.  */

static Value
lower_type_member (FnCtx &fc, VType *t, Expr *e)
{
  VType *u = unalias (t);
  if (u->kind == TK_ENUM)
    {
      resolve_enum (u);
      int i = enum_value_index (u, e->name);
      if (i >= 0)
	{
	  if (u->en->unknown[i])
	    {
	      error_at (e->loc, "the value of %qs is not known yet",
			e->name.c_str ());
	      return error_value ();
	    }
	  if (e->a && strip_parens (e->a)->kind == E_SELECTOR
	      && fc.subst.empty () && !check_type_visible (fc.mod, t, e->loc))
	    return error_value ();
	  return Value (build_int_cst (gcc_type (u), u->en->values[i]), t);
	}
    }
  /* As with the official compiler, an alias has the static methods of
     the type that it names too, but not those of one that that type
     names.  */
  if (t->kind == TK_ALIAS && !t->elem)
    resolve_alias (t);
  for (VType *st = t; st;
       st = st == t && st->kind == TK_ALIAS ? st->elem : nullptr)
    {
      auto sm = st->methods.find ("static:" + e->name);
      if (sm != st->methods.end ())
	return fn_value (fc, sm->second, e);
    }
  FnInfo *m = find_method (t, e->name, nullptr);
  if (m)
    return fn_value (fc, m, e);
  if (u->kind == TK_SUM)
    {
      /* Named variant without payload: Expr.Void.  */
      for (size_t i = 0; i < sum_variant_names (u).size (); i++)
	if (sum_variant_names (u)[i] == e->name)
	  return make_sum (t, (int) i, NULL_TREE);
    }
  error_at (e->loc, "type %qs has no member %qs", t->name.c_str (),
	    e->name.c_str ());
  return error_value ();
}

/* Look up an enum value of T named NAME.  */

Value
lower_enum_shorthand (FnCtx &fc, const std::string &name, VType *t,
		      location_t loc)
{
  (void) fc;
  VType *u = unalias (t);
  if (u->kind == TK_OPTION || u->kind == TK_RESULT)
    u = unalias (u->elem);
  /* As with the official compiler, the enum that a reference refers to,
     as in `status == .on` with `status &Status`.  */
  if (u->kind == TK_PTR && unalias (u->elem)->kind == TK_ENUM)
    {
      t = u->elem;
      u = unalias (t);
    }
  if (u->kind != TK_ENUM)
    {
      error_at (loc, "%<.%s%> used where the expected type %qs is not an "
		     "enum", name.c_str (), t->name.c_str ());
      return error_value ();
    }
  resolve_enum (u);
  int i = enum_value_index (u, name);
  if (i >= 0 && u->en->unknown[i])
    {
      error_at (loc, "the value of %qs is not known yet", name.c_str ());
      return error_value ();
    }
  if (i >= 0)
    return Value (build_int_cst (gcc_type (u), u->en->values[i]),
		  unalias (t)->kind == TK_OPTION
		  || unalias (t)->kind == TK_RESULT ? u : t);
  error_at (loc, "enum %qs has no value %qs", u->name.c_str (),
	    name.c_str ());
  return error_value ();
}

/* Whether E denotes a type; if so store it in *OUT.  */

bool
is_type_expr (FnCtx &fc, Expr *e, VType **out)
{
  TypeCtx ctx = fc.tctx ();
  switch (e->kind)
    {
    case E_TYPE:
      *out = fc.resolve (e->type);
      return true;
    case E_IDENT:
      {
	if (fc.lookup_var (e->name))
	  return false;
	if (find_const (fc.mod, e->name))
	  return false;
	/* As with the official compiler, a function or a global named like
	   a deprecated builtin type, as `byte`, is that function or
	   global.  */
	if (fc.mod && e->targs.empty ()
	    && (e->name == "byte" || e->name == "isize" || e->name == "usize")
	    && (fc.mod->fns.count (e->name) || find_global (fc.mod, e->name)))
	  return false;
	VType *t = lookup_type_name ("", e->name, ctx, e->loc, true);
	if (!t)
	  return false;
	if (!e->targs.empty ())
	  {
	    std::vector<VType *> args;
	    for (auto *a : e->targs)
	      args.push_back (fc.resolve (a));
	    if (t->is_generic_template)
	      t = instantiate_struct (t, args, e->loc);
	  }
	*out = t;
	return true;
      }
    case E_SELECTOR:
      if (e->a && e->a->kind == E_IDENT && !fc.lookup_var (e->a->name))
	{
	  if (e->a->name == "C")
	    {
	      if (comp.c_types.count (e->name))
		{
		  *out = comp.c_types[e->name];
		  return true;
		}
	      return false;
	    }
	  if (!fc.file)
	    return false;
	  FileScope &fs = file_scope (fc.file);
	  auto it = fs.aliases.find (e->a->name);
	  if (it == fs.aliases.end ())
	    return false;
	  auto jt = it->second->types.find (e->name);
	  if (jt == it->second->types.end ())
	    return false;
	  VType *t = jt->second;
	  if (!e->targs.empty () && t->is_generic_template)
	    {
	      std::vector<VType *> args;
	      for (auto *a : e->targs)
		args.push_back (fc.resolve (a));
	      t = instantiate_struct (t, args, e->loc);
	    }
	  *out = t;
	  return true;
	}
      return false;
    default:
      return false;
    }
}

/* Find a field NAME in struct T, searching embedded structs.  Returns
   the path of field names.  */

static bool
find_struct_field (VType *t, const std::string &name,
		   std::vector<const FieldInfo *> &path)
{
  t = unalias (t);
  if (t->kind != TK_STRUCT)
    return false;
  resolve_struct (t);
  for (auto &f : t->st->fields)
    if (f.name == name)
      {
	path.push_back (&f);
	return true;
      }
  /* As V's documentation has it, `@type` is the field `type` of C too.  */
  if ((t->is_c || t->in_c_struct) && !name.empty () && name[0] == '@')
    for (auto &f : t->st->fields)
      if (f.name == plain_name (name))
	{
	  path.push_back (&f);
	  return true;
	}
  /* Also through an embedded reference, an alias of one, to a struct,
     whose fields are promoted as those of a struct, as with the official
     compiler.  */
  for (auto &f : t->st->fields)
    if (f.is_embed)
      {
	VType *et = unalias (f.type);
	if (et->kind == TK_PTR && et->elem)
	  et = et->elem;
	path.push_back (&f);
	if (find_struct_field (et, name, path))
	  return true;
	path.pop_back ();
      }
  return false;
}

/* The struct that declares the field that PATH, which find_struct_field found
   in T, ends with.  */

static VType *
field_owner (VType *t, const std::vector<const FieldInfo *> &path)
{
  t = unalias (t);
  for (size_t i = 0; i + 1 < path.size (); i++)
    {
      t = unalias (path[i]->type);
      while (t->kind == TK_PTR && t->elem)
	t = unalias (t->elem);
    }
  return t;
}

/* Report the use at LOC of the field NAME of a value of type T, or of what a
   reference T is to, if the module of the struct keeps it private.  */

bool
check_visible_field (FnCtx &fc, VType *t, const std::string &name,
		     location_t loc)
{
  VType *u = t ? unalias (t) : nullptr;
  while (u && u->kind == TK_PTR && u->elem)
    u = unalias (u->elem);
  if (u && u->kind == TK_SHARED)
    u = unalias (u->elem);
  if (!u)
    return true;
  if (u->kind == TK_SUM)
    {
      /* A field of the variants.  */
      for (VType *v : sum_variants (u))
	if (v && unalias (v)->kind == TK_STRUCT
	    && !check_visible_field (fc, v, name, loc))
	  return false;
      return true;
    }
  std::vector<const FieldInfo *> path;
  if (u->kind != TK_STRUCT || !find_struct_field (u, name, path))
    return true;
  VType *o = field_owner (u, path);
  if (path.back ()->is_pub || path.back ()->is_global || o->is_c
      || o->in_c_struct || !o->mod || may_use_private (fc, o->mod))
    return true;
  /* The official compiler does not see it through an alias, an embedded
     struct or a type parameter.  */
  bool alias = false;
  for (VType *a = t; a; a = a->kind == TK_PTR || a->kind == TK_SHARED
			    ? a->elem : nullptr)
    alias |= a->kind == TK_ALIAS;
  return !stricter_rule (loc, alias || path.size () > 1 || !fc.subst.empty ()
			 ? Upstream::none : Upstream::error,
			 "field %<%s.%s%> is not public", o->name.c_str (),
			 name.c_str ());
}

Value
field_access (FnCtx &fc, Value obj, const std::string &name,
	      location_t loc, bool quiet, const std::vector<int> *only)
{
  if (!obj.ok ())
    return error_value ();
  /* Auto dereference.  */
  while (unalias (obj.type)->kind == TK_PTR)
    {
      VType *e = unalias (unalias (obj.type)->elem);
      if (e->kind == TK_VOID)
	break;
      Value d (build_simple_mem_ref (obj.t), unalias (obj.type)->elem);
      d.lvalue = true;
      /* As deref_place has it.  */
      d.is_mut = obj.is_mut || !obj.lvalue || obj.mut_ref;
      obj = d;
    }
  VType *t = unalias (obj.type);
  switch (t->kind)
    {
    case TK_STRING:
      if (name == "len")
	return Value (str_field (obj.t, "len"), bt.int_);
      if (name == "str")
	return Value (str_field (obj.t, "str"), bt.byteptr);
      if (name == "is_lit")
	return Value (str_field (obj.t, "is_lit"), bt.int_);
      break;
    case TK_ARRAY:
      /* As V's documentation has it, the fields of an array are
	 read-only: only unsafe code modifies them.  */
      if (name == "len" || name == "cap" || name == "element_size"
	  || name == "offset" || name == "flags")
	{
	  /* The flags are an ArrayFlags, as in the official builtin
	     module, where the library declares that flag enum; like the
	     field, it is an int.  */
	  VType *ft = name == "flags" && bt.array_flags ? bt.array_flags
						      : bt.int_;
	  Value r (arr_field (obj.t, name.c_str ()), ft);
	  r.lvalue = obj.lvalue;
	  r.array_field = obj.is_mut;
	  return r;
	}
      if (name == "data")
	{
	  Value r (arr_field (obj.t, "data"), bt.voidptr);
	  r.lvalue = obj.lvalue;
	  r.array_field = obj.is_mut;
	  return r;
	}
      break;
    case TK_FIXED:
      if (name == "len")
	return Value (isize_cst (t->len), bt.int_);
      break;
    case TK_MAP:
      if (name == "len")
	return Value (build_call_n (rt ("__v_map_len"), 1, obj.t), bt.int_);
      break;
    case TK_CHAN:
      if (name == "len")
	return Value (build_call_n (rt ("__v_chan_len"), 1, obj.t), bt.int_);
      if (name == "cap")
	return Value (build_call_n (rt ("__v_chan_cap"), 1, obj.t), bt.int_);
      if (name == "closed")
	return Value (build_call_n (rt ("__v_chan_closed"), 1, obj.t),
		      bt.bool_);
      break;
    case TK_STRUCT:
      {
	std::vector<const FieldInfo *> path;
	if (find_struct_field (t, name, path))
	  {
	    complete_struct (t);
	    Value cur = obj;
	    for (const FieldInfo *f : path)
	      {
		VType *ct = unalias (cur.type);
		while (ct->kind == TK_PTR)
		  {
		    bool m = cur.is_mut || !cur.lvalue || cur.mut_ref;
		    unsigned char through = cur.through_union ? 2 : 0;
		    cur = Value (build_simple_mem_ref (cur.t), ct->elem);
		    cur.lvalue = true;
		    cur.is_mut = m;
		    cur.through_union = through;
		    ct = unalias (cur.type);
		  }
		complete_struct (ct);
		if (!f->field)
		  return error_value ();
		Value n (build3 (COMPONENT_REF, TREE_TYPE (f->field), cur.t,
				 f->field, NULL_TREE), f->type);
		n.lvalue = true;
		/* As V's documentation has it, a field may be modified if its
		   struct may be and it is declared mutable; through an
		   embedded struct, whatever section declares it.  The
		   official compiler does not check the fields that embedded
		   structs promote.  */
		n.is_mut = cur.is_mut
			   && (f->is_mut || f->is_global || f->is_embed
			       || (flag_v_issue_compatible
				   && path.size () > 1));
		if (cur.is_mut && !n.is_mut)
		  {
		    n.imm_field = f;
		    n.imm_owner = ct;
		  }
		n.union_member = ct->st && ct->st->is_union && !ct->is_c;
		n.through_union = cur.through_union ? cur.through_union
				  : n.union_member;
		n.sum_payload = cur.sum_payload;
		n.held_in = cur.held_in;
		cur = n;
	      }
	    return cur;
	  }
	break;
      }
    case TK_IFACE:
      {
	int idx = iface_field_index (t, name);
	if (idx >= 0)
	  {
	    resolve_iface (t);
	    VType *ft = t->iface->fields[idx].type;
	    tree o = obj.lvalue ? obj.t : save_to_tmp (fc, obj.t);
	    tree itab = fold_convert (build_pointer_type (itab_type (t)),
				      component (o, "_itab"));
	    tree offs = component (build_simple_mem_ref (itab), "offsets");
	    tree off = build4 (ARRAY_REF, TREE_TYPE (TREE_TYPE (offs)), offs,
			       size_int (idx), NULL_TREE, NULL_TREE);
	    /* An interface value that holds a null reference has fields
	       that read as zero, as with the official compiler: those of a
	       zeroed temporary.  */
	    tree objp = component (o, "_object");
	    tree zt = fc.tmp (gcc_type (ft));
	    v_mark_addressable (zt);
	    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (zt), zt, zero_val (ft).t));
	    tree addr = fold_build3 (COND_EXPR, ptr_type_node,
				     build2 (NE_EXPR, boolean_type_node, objp,
					     null_pointer_node),
				     fold_build_pointer_plus
				       (objp, fold_convert (sizetype, off)),
				     fold_convert (ptr_type_node,
						   build_fold_addr_expr (zt)));
	    Value r (build_simple_mem_ref (fold_convert
					   (build_pointer_type (gcc_type (ft)),
					    addr)), ft);
	    r.lvalue = true;
	    /* As with the official compiler, only those of the `mut:`
	       section may be modified, also in unsafe code.  */
	    bool changes = obj.is_mut || !obj.lvalue || obj.mut_ref;
	    r.is_mut = changes && t->iface->fields[idx].is_mut;
	    if (changes && !r.is_mut)
	      {
		r.imm_field = &t->iface->fields[idx];
		r.imm_owner = t;
	      }
	    return r;
	  }
	break;
      }
    case TK_SUM:
      {
	/* A field shared by all variants, or, as with the official
	   compiler, by those that a match branch of several narrows the
	   value to, ONLY.  */
	const std::vector<VType *> &vs = sum_variants (t);
	if (vs.empty ())
	  break;
	std::vector<int> idx;
	if (only)
	  idx = *only;
	else
	  for (size_t i = 0; i < vs.size (); i++)
	    idx.push_back ((int) i);
	VType *ft = nullptr;
	bool all = true;
	for (int k : idx)
	  {
	    VType *vv = k >= 0 && (size_t) k < vs.size () ? vs[k] : nullptr;
	    std::vector<const FieldInfo *> path;
	    /* Also the len of arrays, maps and strings, and the cap of
	       arrays.  */
	    VType *vu = vv ? unalias (vv) : nullptr;
	    VType *bf = nullptr;
	    if (vu && ((name == "len"
			&& (vu->kind == TK_ARRAY || vu->kind == TK_MAP
			    || vu->kind == TK_STRING))
		       || (name == "cap" && vu->kind == TK_ARRAY)))
	      bf = bt.int_;
	    /* A variant that is a sum itself has the fields that all of its
	       own variants have, as with the official compiler.  */
	    VType *nested_ft = nullptr;
	    if (vu && vu->kind == TK_SUM && vu != t && !bf)
	      {
		bool saved = fc.discard;
		fc.discard = true;
		fc.push_stmts ();
		Value nv (build_constructor (gcc_type (vv), NULL), vv);
		nv.lvalue = false;
		Value nf = field_access (fc, nv, name, loc, true);
		fc.pop_stmts ();
		fc.discard = saved;
		if (nf.ok ())
		  nested_ft = nf.type;
	      }
	    if (!vv
		|| (!bf && !nested_ft && !find_struct_field (vv, name, path)))
	      {
		all = false;
		break;
	      }
	    VType *this_ft = bf ? bf : nested_ft ? nested_ft
			     : path.back ()->type;
	    if (!ft)
	      ft = this_ft;
	    else if (unalias (ft) != unalias (this_ft))
	      all = false;
	  }
	/* A field that only one variant has, of a sum that cannot be smart
	   cast, as what a call gives or an element, is that variant's, which
	   the sum must hold, as with the official compiler.  */
	Expr *src = obj.src ? strip_parens (obj.src) : nullptr;
	if ((!all || !ft) && !only && src
	    && (src->kind == E_CALL || src->kind == E_INDEX))
	  {
	    int uk = -1, count = 0;
	    for (size_t k = 0; k < vs.size (); k++)
	      {
		std::vector<const FieldInfo *> path;
		if (vs[k] && find_struct_field (vs[k], name, path))
		  {
		    uk = (int) k;
		    count++;
		  }
	      }
	    if (count == 1)
	      {
		tree s = obj.lvalue ? obj.t : save_to_tmp (fc, obj.t);
		if (!obj.lvalue)
		  v_mark_addressable (s);
		tree held = build_v_string (obj.type->name);
		for (size_t k = vs.size (); k-- > 0;)
		  if (vs[k])
		    held = build3 (COND_EXPR, gcc_string_type (),
				   build2 (EQ_EXPR, boolean_type_node,
					   sum_tag (s),
					   build_int_cst (unsigned_type_node, k)),
				   build_v_string (qualified_type_name (vs[k])),
				   held);
		tree call = build_call_n (rt ("__v_panic_as"), 2, held,
					  build_v_string (qualified_type_name
							  (vs[uk])));
		SET_EXPR_LOCATION (call, loc);
		fc.add (build3 (COND_EXPR, void_type_node,
				build2 (NE_EXPR, boolean_type_node, sum_tag (s),
					build_int_cst (unsigned_type_node, uk)),
				call, build_empty_stmt (loc)));
		Value pv (sum_payload (s, t, uk), vs[uk]);
		pv.lvalue = true;
		pv.is_mut = obj.is_mut;
		pv.sum_payload = obj.is_mut && obj.lvalue;
		if (obj.lvalue)
		  pv.held_in = tree_cons (build_int_cst (unsigned_type_node,
							 uk), sum_tag (s),
					  obj.held_in);
		return field_access (fc, pv, name, loc, quiet);
	      }
	  }
	if (!all || !ft)
	  break;
	tree s = obj.lvalue ? obj.t : save_to_tmp (fc, obj.t);
	/* Of a sum in storage, the field of the variant that it holds, which
	   may be assigned to, as V's documentation has it.  */
	if (obj.lvalue)
	  {
	    /* The sum may be replaced by one of another variant, whose field is
	       somewhere else, while the place is in use.  */
	    bool guarded = !flag_v_issue_compatible && fc.unsafe_depth == 0
			   && !fc.discard && !fc.common_field;
	    if (guarded && !DECL_P (s))
	      s = build_simple_mem_ref (save_to_tmp (fc, addr_of (fc, obj)));
	    tree pt = build_pointer_type (gcc_type (ft));
	    tree addr = NULL_TREE;
	    bool lv = true, mut = true;
	    unsigned char through = 0;
	    for (size_t n = idx.size (); n-- > 0 && lv;)
	      {
		size_t i = (size_t) idx[n];
		Value pv (sum_payload (s, t, (int) i), vs[i]);
		pv.lvalue = true;
		pv.is_mut = obj.is_mut;
		bool saved_common = fc.common_field;
		fc.common_field = true;
		Value fv = field_access (fc, pv, name, loc, true);
		fc.common_field = saved_common;
		if (!fv.ok () || !fv.lvalue)
		  {
		    lv = false;
		    break;
		  }
		/* The official compiler does not check whether the variants
		   declare the field mutable.  */
		mut &= fv.is_mut || (flag_v_issue_compatible && obj.is_mut);
		through = std::max (through, fv.through_union);
		tree a = fold_convert (pt, addr_of (fc, fv));
		if (!addr)
		  addr = only ? build3 (COND_EXPR, pt,
				       build2 (EQ_EXPR, boolean_type_node,
					       sum_tag (s),
					       build_int_cst (unsigned_type_node,
							      i)),
				       a,
				       build2 (COMPOUND_EXPR, pt,
					       build_panic ("the value has no "
							    "field " + name
							    + " any more", loc),
					       build_int_cst (pt, 0)))
			      : a;
		else
		  addr = build3 (COND_EXPR, pt,
				 build2 (EQ_EXPR, boolean_type_node, sum_tag (s),
					 build_int_cst (unsigned_type_node, i)),
				 a, addr);
	      }
	    if (lv && addr)
	      {
		Value r (build_simple_mem_ref (addr), ft);
		r.lvalue = true;
		r.is_mut = obj.is_mut && mut;
		r.through_union = through;
		r.sum_payload = obj.is_mut;
		if (guarded)
		  r.held_in = tree_cons (save_to_tmp (fc, unshare_expr (addr)),
					 addr, obj.held_in);
		return r;
	      }
	  }
	tree res = fc.tmp (gcc_type (ft));
	/* Another variant, which the value of a narrowed match subject was
	   since replaced with, has no such field.  */
	tree sw = only ? build_panic ("the value has no field " + name
				      + " any more", loc) : NULL_TREE;
	unsigned char through = 0;
	for (size_t n = idx.size (); n-- > 0;)
	  {
	    size_t i = (size_t) idx[n];
	    Value pv (sum_payload (s, t, (int) i), vs[i]);
	    pv.lvalue = true;
	    bool saved_common = fc.common_field;
	    fc.common_field = true;
	    Value fv = field_access (fc, pv, name, loc, true);
	    fc.common_field = saved_common;
	    through = std::max (through, fv.through_union);
	    tree set = build2 (MODIFY_EXPR, TREE_TYPE (res), res, fv.t);
	    if (!sw)
	      sw = set;
	    else
	      sw = build3 (COND_EXPR, void_type_node,
			   build2 (EQ_EXPR, boolean_type_node, sum_tag (s),
				   build_int_cst (unsigned_type_node, i)),
			   set, sw);
	  }
	fc.add (sw);
	Value r (res, ft);
	r.through_union = through;
	return r;
      }
    default:
      break;
    }
  if (!quiet)
    error_at (loc, "type %qs has no field %qs", obj.type->name.c_str (),
	      name.c_str ());
  return error_value ();
}

/* typeof(field.typ) and friends: the type a reflection variable
   stands for, or null.  */

static VType *
reflected_type (FnCtx &fc, Expr *e)
{
  /* f.$(f.name) of the variable of `$for f in T.fields': a value of the
     type of the field, as the official compiler has it.  */
  if (e && e->kind == E_COMPTIME_SELECTOR && e->a && e->a->kind == E_IDENT)
    {
      auto it = fc.ct.find (e->a->name);
      if (it != fc.ct.end () && it->second.kind == "field")
	return it->second.type;
    }
  /* typeof(field) of the variable itself too.  */
  if (e && strip_parens (e)->kind == E_IDENT)
    {
      auto it = fc.ct.find (strip_parens (e)->name);
      if (it != fc.ct.end () && it->second.kind == "field")
	return it->second.type;
    }
  if (!e || e->kind != E_SELECTOR || !e->a || e->a->kind != E_IDENT)
    return nullptr;
  auto it = fc.ct.find (e->a->name);
  if (it == fc.ct.end ())
    return nullptr;
  if (e->name == "typ" || e->name == "type" || e->name == "unaliased_typ")
    return e->name == "unaliased_typ" ? unalias (it->second.type)
				      : it->second.type;
  if (e->name == "return_type" && it->second.method)
    {
      resolve_fn (it->second.method);
      return it->second.method->ret ? it->second.method->ret : bt.void_;
    }
  return nullptr;
}

/* typeof(x).key_type and friends: the related type, or null.  */

VType *
type_meta (VType *t, const std::string &name)
{
  VType *u = unalias (t);
  if (name == "unaliased_typ")
    return u;
  if (name == "key_type" && u->kind == TK_MAP)
    return u->elem;
  if (name == "value_type" && u->kind == TK_MAP)
    return u->elem2;
  if (name == "element_type" && (u->kind == TK_ARRAY || u->kind == TK_FIXED
				 || u->kind == TK_CHAN))
    return u->elem;
  if (name == "payload_type" && (u->kind == TK_OPTION
				 || u->kind == TK_RESULT))
    return u->elem;
  /* As with the official compiler, also of an option or a result of a
     pointer.  */
  if (name == "pointee_type"
      && (u->kind == TK_OPTION || u->kind == TK_RESULT) && u->elem
      && unalias (u->elem)->kind == TK_PTR)
    u = unalias (u->elem);
  if (name == "pointee_type" && u->kind == TK_PTR)
    return u->elem;
  return nullptr;
}

/* Whether NAME is a property of types that is a type: key_type, ...  */

static bool
type_meta_name_p (const std::string &name)
{
  return name == "key_type" || name == "value_type"
	 || name == "element_type" || name == "payload_type"
	 || name == "pointee_type" || name == "unaliased_typ";
}

/* The type that the compile-time type expression E stands for, or null:
   typeof(x), a generic parameter T, field.typ of a reflection loop, and
   their related types, as typeof(x).payload_type.pointee_type.  */

VType *
comptime_type_expr (FnCtx &fc, Expr *e)
{
  if (!e)
    return nullptr;
  VType *t = nullptr;
  if (e->kind == E_TYPEOF)
    {
      if (e->type)
	t = fc.resolve (e->type);
      else if (VType *rt_ = reflected_type (fc, e->a))
	t = rt_;
      /* typeof(T.key_type): the type that the property names, as with
	 the official compiler.  */
      else if (e->a && e->a->kind == E_SELECTOR
	       && type_meta_name_p (e->a->name)
	       && (t = comptime_type_expr (fc, e->a)))
	;
      else if (e->a)
	{
	  /* typeof does not evaluate its operand.  */
	  fc.type_only++;
	  fc.push_stmts ();
	  Value v = lower_expr (fc, e->a);
	  fc.pop_stmts ();
	  fc.type_only--;
	  t = v.ok () ? default_literal (v).type : nullptr;
	}
    }
  else if (e->kind == E_IDENT && !fc.lookup_var (e->name)
	   && fc.subst.count (e->name))
    t = fc.subst[e->name];
  else if (e->kind == E_SELECTOR && e->a)
    {
      if ((t = reflected_type (fc, e)))
	;
      else if (type_meta_name_p (e->name))
	{
	  VType *b = comptime_type_expr (fc, e->a);
	  if (b && !is_error (b))
	    t = type_meta (b, e->name);
	}
    }
  return t && !is_error (t) ? t : nullptr;
}

/* The type a typeof(x).payload_type-like expression stands for.  */

VType *
typeof_meta_type (FnCtx &fc, Expr *e)
{
  /* typeof[T]() and typeof(x) as types, as in $zero(typeof[T]()).  */
  if (e && e->kind == E_TYPEOF)
    return comptime_type_expr (fc, e);
  if (!e || e->kind != E_SELECTOR || !e->a)
    return nullptr;
  return comptime_type_expr (fc, e);
}

/* As V's documentation has it, refuse outside unsafe to read M where it is in
   a member of a union, or was reached through one, or to take its address.
   Returns false after reporting an error.  UPSTREAM is what the official V
   compiler does: it only warns, and only where a selector names the member.  */

bool
union_read_ok (FnCtx &fc, Value &m, location_t loc, Upstream upstream)
{
  if (!m.through_union)
    return true;
  m.through_union = 0;
  if (fc.unsafe_depth > 0 || fc.discard || translated_code (fc))
    return true;
  return !unsafe_rule (fc, loc, unless_generic (fc, upstream),
		       "reading a union field (or its address) requires "
		       "%<unsafe%>");
}

/* Whether T is a union, or a reference to one, whose members the official V
   compiler has an opinion on.  */

static Upstream
union_upstream (VType *t)
{
  VType *u = unalias (t);
  while (u->kind == TK_PTR && u->elem)
    u = unalias (u->elem);
  return u->kind == TK_STRUCT && u->st && u->st->is_union
	 ? Upstream::warning : Upstream::none;
}

/* The method NAME of OBJ as a value, obj.method, or null if OBJ has
   none: as with the official V compiler, a closure over a copy of the
   receiver, or with a reference receiver, over the reference, which may be
   to the stack, so that it is only for unsafe code and @[heap] structs.  */

static Value
bound_method_value (FnCtx &fc, Value obj, Expr *e, bool *found)
{
  *found = true;
  if (FnInfo *m = c_receiver_method (find_method (obj.type, e->name, nullptr),
				     unalias (obj.type)->kind == TK_PTR))
    {
      /* obj.method[T] of a generic method: its instance, after the type
	 arguments of the receiver, as a call has them.  */
      if (m->is_generic && !m->generic_of)
	{
	  if (e->targs.empty ())
	    {
	      error_at (e->loc, "generic method %qs used as a value needs "
			"type arguments", e->name.c_str ());
	      return error_value ();
	    }
	  std::vector<VType *> targs;
	  for (auto *t : e->targs)
	    targs.push_back (fc.resolve (t));
	  if (targs.size () < m->generic_params.size () && !m->subst.empty ())
	    {
	      std::vector<VType *> full;
	      for (auto &g : m->generic_params)
		if (m->subst.count (g))
		  full.push_back (m->subst[g]);
	      for (auto *t : targs)
		full.push_back (t);
	      targs = full;
	    }
	  m = instantiate_fn (m, targs, e->loc);
	  if (!m)
	    return error_value ();
	}
      resolve_fn (m);
      if (!unsafe_fn_value_ok (fc, m, e->loc))
	return error_value ();
      bool by_ref = m->recv_ptr && !m->recv_mut;
      VType *ur = m->recv ? unalias (m->recv) : nullptr;
      /* A method whose receiver is a value is bound to a copy of what a
	 reference refers to now, as with the official compiler.  */
      if (!m->recv_ptr && !m->recv_shared && ur && ur->kind != TK_PTR)
	while (unalias (obj.type)->kind == TK_PTR)
	  obj = deref (obj);
      /* The official compiler takes the method of an instance of a generic
	 struct as a value even so, referring to the receiver: one that
	 cannot change is then the same as a copy of it, which is what it
	 refers to here, and another one is refused but in the issue-compatible
	 mode.  */
      bool generic_recv = ur && ur->generic_of;
      if (by_ref && fc.unsafe_depth == 0 && generic_recv
	  && unalias (obj.type)->kind != TK_PTR
	  && (!obj.lvalue || (!obj.is_mut && !obj.mut_ref && !obj.ref_param)))
	by_ref = false;
      else if (by_ref && fc.unsafe_depth == 0
	       && !(ur && ur->kind == TK_STRUCT && ur->st && ur->st->is_heap)
	       && unsafe_rule (fc, e->loc, generic_recv ? Upstream::none
						    : Upstream::error,
			       "method %<%s.%s%> cannot be used as a value "
			       "outside %<unsafe%> blocks as its receiver "
			       "might refer to an object stored on stack; "
			       "consider declaring %qs as %<@[heap]%>",
			       m->recv->name.c_str (), e->name.c_str (),
			       m->recv->name.c_str ()))
	return error_value ();
      /* A `mut` method of a variable, or of a field of one, given as an
	 argument or that a local only calls, refers to it, as with the
	 official compiler: the variable then lives on the heap, or a `mut`
	 parameter refers to it; another one refers to a copy of it (see
	 collect_bound_mut_refs).  */
      Expr *root = e->a;
      while (root && (root->kind == E_SELECTOR || root->kind == E_PAREN))
	root = root->a;
      if (m->recv_mut && obj.lvalue && root && root->kind == E_IDENT
	  && bound_mut_ref_sites.count (e))
	if (LocalVar *lv = fc.lookup_var (root->name))
	  if (lv->is_ref && !lv->is_shared && !lv->captured)
	    by_ref = true;
      /* The official compiler has one of an element of an array or a map
	 refer to the element, where it is now.  */
      if (flag_v_issue_compatible && m->recv_mut)
	for (Expr *x = strip_parens (e->a); x && (x->kind == E_SELECTOR
						 || x->kind == E_INDEX);
	     x = x->a ? strip_parens (x->a) : nullptr)
	  if (x->kind == E_INDEX)
	    {
	      /* Not the copy that reading a map gives.  */
	      VType *mt = expr_static_type (fc, strip_parens (x->a));
	      if (mt && unalias (mt)->kind == TK_MAP && !fc.discard
		  && (x->b->kind == E_STRING || x->b->kind == E_INT
		      || x->b->kind == E_IDENT))
		{
		  Value place = lower_lvalue (fc, e->a);
		  if (place.ok ())
		    obj = place;
		}
	      by_ref |= obj.lvalue;
	      break;
	    }
      return bound_method_closure (fc, obj, e->name, m->params,
				   m->param_mut, m->ret, m->variadic, by_ref,
				   m->recv_mut, e->loc);
    }
  VType *u = unalias (obj.type);
  while (u->kind == TK_PTR)
    u = unalias (u->elem);
  int idx = -1;
  if (u->kind == TK_IFACE && iface_method_slot (u, e->name, &idx) && idx >= 0)
    {
      const IfaceMethod &im = u->iface->methods[idx];
      return bound_method_closure (fc, obj, e->name, im.params,
				   im.param_mut, im.ret, im.variadic, false,
				   im.is_mut, e->loc);
    }
  /* The str() that gvc gives a value of a type without its own, as of a
     number: as with the official compiler, a value too.  */
  if (e->name == "str" && u->kind != TK_VOID && u->kind != TK_IFACE
      && u->kind != TK_STRUCT && u->kind != TK_SUM)
    return bound_method_closure (fc, obj, e->name, {}, {}, bt.string, false,
				 false, false, e->loc);
  *found = false;
  return Value ();
}

/* The property NAME of the type T, as in typeof(x).NAME or T.NAME: set
   *R and return true if there is such a property.  */

/* The references of T, through an option or a result, whose payload's
   the official compiler counts.  */

int
type_indirections (VType *t)
{
  VType *x = unalias (t);
  if (x && (x->kind == TK_OPTION || x->kind == TK_RESULT) && x->elem)
    x = unalias (x->elem);
  int n = 0;
  for (; x && x->kind == TK_PTR; x = unalias (x->elem))
    n++;
  return n;
}

static bool
type_property (VType *t, const std::string &name, Value *r)
{
  auto idx_of = [] (VType *x) {
    /* The official indexes of the builtin types, and a stable hash of the
       name of the others.  */
    return Value (type_index_cst (x), bt.int_);
  };
  if (name == "name")
    *r = Value (build_v_string (t->name), bt.string);
  else if (name == "idx" || name == "typ")
    *r = idx_of (t);
  else if (VType *mt = type_meta (t, name))
    *r = idx_of (mt);
  else if (name == "indirections")
    *r = Value (isize_cst (type_indirections (t)), bt.int_);
  else
    return false;
  return true;
}

/* Whether X is a value that a smart cast narrows from an interface to
   a type that it holds, other than an interface or a reference.  */

bool
iface_narrowed_p (FnCtx &fc, Expr *x)
{
  std::string p;
  if (!x || !expr_path (x, p))
    return false;
  const SmartCast *c = fc.find_cast (p);
  return c && c->from && c->to && unalias (c->from)->kind == TK_IFACE
	 && unalias (c->to)->kind != TK_IFACE
	 && unalias (c->to)->kind != TK_PTR;
}

/* T, the type of X for typeof: as V's documentation has it, a value that
   a smart cast narrows from an interface to the type that it holds is a
   reference to it there, `&Dog`.  */

static VType *
typeof_narrowed (FnCtx &fc, Expr *x, VType *t)
{
  if (t && !is_error (t) && iface_narrowed_p (fc, x)
      && unalias (t)->kind != TK_IFACE && unalias (t)->kind != TK_PTR)
    return ptr_to (t);
  return t;
}

static Value lower_typeof (FnCtx &fc, Expr *e);

/* Whether X, of the type T, names the variadic parameter of the function,
   whose type typeof names `...E', as with the official compiler.  */

static bool
variadic_param_p (FnCtx &fc, Expr *x, VType *t)
{
  if (!x || x->kind != E_IDENT || !fc.fn || !fc.fn->variadic
      || fc.fn->param_names.empty () || fc.fn->param_names.back () != x->name
      || !t || unalias (t)->kind != TK_ARRAY)
    return false;
  LocalVar *lv = fc.lookup_var (x->name);
  return lv && lv->is_param;
}

Value
lower_selector (FnCtx &fc, Expr *e, VType *expected)
{
  Expr *a = e->a;
  /* typeof(x).payload_type.idx, T.pointee_type.name, ... and the
     variant_types of a sum type, as the indices of its variants.  */
  if ((a->kind == E_SELECTOR && type_meta_name_p (a->name))
      || e->name == "variant_types")
    if (VType *t = comptime_type_expr (fc, a))
      {
	if (e->name == "variant_types")
	  {
	    if (unalias (t)->kind != TK_SUM)
	      {
		error_at (e->loc, "%qs is not a sum type", t->name.c_str ());
		return error_value ();
	      }
	    std::vector<tree> idxs;
	    for (VType *vt : sum_variants (unalias (t)))
	      {
		Value r;
		if (vt && type_property (vt, "idx", &r))
		  idxs.push_back (r.t);
	      }
	    return make_array_from (fc, array_of (bt.int_), idxs);
	  }
	Value r;
	if (type_property (t, e->name, &r))
	  return r;
      }
  /* typeof(x).name / .idx */
  if (a->kind == E_TYPEOF)
    {
      /* In a match branch of several variants, the name of the variant
	 that X holds.  */
      std::string vpath;
      if (e->name == "name" && !a->type && a->a && expr_path (a->a, vpath)
	  && fc.find_variant_set (vpath))
	return lower_typeof (fc, a);
      VType *t = nullptr;
      /* The official compiler has no name for what typeof(x).payload_type
	 and typeof(x).pointee_type stand for.  */
      if (flag_v_issue_compatible && e->name == "name" && !a->type && a->a
	  && a->a->kind == E_SELECTOR && a->a->a
	  && a->a->a->kind == E_TYPEOF
	  && (a->a->name == "payload_type" || a->a->name == "pointee_type"))
	return Value (build_v_string ("unknown"), bt.string);
      if (a->type)
	t = fc.resolve (a->type);
      else if (VType *rt_ = reflected_type (fc, a->a))
	t = rt_;
      /* typeof(T.key_type).name: of the type that the property names.  */
      else if (a->a && a->a->kind == E_SELECTOR
	       && type_meta_name_p (a->a->name)
	       && (t = comptime_type_expr (fc, a->a)))
	;
      else
	{
	  /* Evaluate for the type only.  Like V, an integer literal is an
	  `int literal', but a float literal is an `f64'.  */
	  WholeValue whole (fc, a->a);
	  fc.type_only++;
	  fc.push_stmts ();
	  Value v = lower_expr (fc, a->a);
	  fc.pop_stmts ();
	  fc.type_only--;
	  bool lit = a->a->kind == E_INT;
	  t = lit ? v.type : default_literal (v).type;
	  /* A struct literal of an alias is one of the struct that it
	     names, as with the official compiler.  */
	  if (v.ok () && t->kind == TK_ALIAS
	      && unalias (t)->kind == TK_STRUCT
	      && strip_parens (a->a)->kind == E_STRUCT_INIT)
	    t = unalias (t);
	  if (v.ok () && !whole.weak)
	    t = issue_arith_type (a->a, typeof_narrowed (fc, a->a, t));
	}
      if (is_error (t))
	return error_value ();
      if (e->name == "name" && !a->type && variadic_param_p (fc, a->a, t))
	return Value (build_v_string ("..." + unalias (t)->elem->name),
		      bt.string);
      /* The type of a named variant in `$for v in Expr.variants` is the
	 variant, Expr.Count, as with the official V compiler.  */
      if (e->name == "name" && a->a && a->a->kind == E_SELECTOR
	  && a->a->name == "typ" && a->a->a && a->a->a->kind == E_IDENT
	  && fc.ct.count (a->a->a->name))
	{
	  auto &b = fc.ct[a->a->a->name];
	  if (b.kind == "variant" && b.owner)
	    {
	      VType *ou = unalias (b.owner);
	      const std::vector<std::string> &vn = sum_variant_names (ou);
	      if (b.index >= 0 && (size_t) b.index < vn.size ()
		  && !vn[b.index].empty ())
		{
		  VType *vt = sum_variants (ou)[b.index];
		  if (!vt || vn[b.index] != vt->name)
		    return Value (build_v_string (variant_type_name
						  (b.owner, vn[b.index])),
				  bt.string);
		}
	    }
	}
      /* As the official compiler, the name of a mutable parameter's or
	 receiver's type is that of a reference to it, which it is, also in
	 a closure that captures it.  */
      if (e->name == "name" && a->a && a->a->kind == E_IDENT)
	if (LocalVar *lv = fc.lookup_var (a->a->name))
	  {
	    /* That of a `mut a ?T` parameter is `?&T`, as the option holds
	       a reference to the caller's value.  */
	    if (lv->is_mut_param && lv->is_param && t->kind == TK_OPTION
		&& t->elem)
	      return Value (build_v_string ("?" + ptr_to (t->elem)->name),
			    bt.string);
	    /* That of a `mut p &T` parameter is the reference that it is,
	       `&T`.  */
	    if (((lv->is_mut_param && lv->is_param) || lv->captured_ref)
		&& unalias (lv->type)->kind != TK_PTR)
	      t = ptr_to (t);
	    /* And that of a shared variable is `shared T`, `shared &T`
	       when it was made with a reference.  */
	    if (lv->is_shared)
	      return Value (build_v_string ("shared "
					    + (lv->shared_ref ? ptr_to (t)
					       : t)->name), bt.string);
	  }
      /* And that of `typeof[T]()` names the types of the module that
	 it is in without their module, as with the official compiler:
	 `&Node`, `Box[int]`.  */
      if (e->name == "name" && a->type && fc.mod && fc.mod->path != "main"
	  && fc.mod->path != "builtin")
	{
	  size_t dot = fc.mod->path.rfind ('.');
	  std::string q = (dot == std::string::npos ? fc.mod->path
			   : fc.mod->path.substr (dot + 1)) + ".";
	  std::string n = t->name, out;
	  for (size_t i = 0; i < n.size ();)
	    if (n.compare (i, q.size (), q) == 0
		&& (i == 0 || !(ISALNUM (n[i - 1]) || n[i - 1] == '_'
				|| n[i - 1] == '.')))
	      i += q.size ();
	    else
	      out += n[i++];
	  return Value (build_v_string (out), bt.string);
	}
      Value r;
      if (type_property (t, e->name, &r))
	return r;
      error_at (e->loc, "unknown type property %qs", e->name.c_str ());
      return error_value ();
    }
  /* T.name, T.idx... of a generic parameter T: its type argument's, also
     when that is an enum with a value of that name.  */
  if (a->kind == E_IDENT && !fc.lookup_var (a->name)
      && fc.subst.count (a->name))
    {
      VType *t = fc.subst[a->name];
      Value r;
      if (t && !is_error (t) && type_property (t, e->name, &r))
	return r;
    }
  if (a->kind == E_IDENT && !fc.lookup_var (a->name))
    {
      /* Compile-time loop variables: field.name etc.  */
      if (fc.ct.count (a->name))
	return lower_comptime_selector (fc, e, expected);
      /* C.name  */
      if (a->name == "C")
	{
	  if (FnInfo *cf = find_c_fn (fc.mod, e->name))
	    return fn_value (fc, cf, nullptr);
	  auto g = comp.c_globals.find (e->name);
	  if (g != comp.c_globals.end ())
	    {
	      tree v = global_value (g->second);
	      /* The memory orders of the functions of atomic.h, which are
		 compiled inline, are constants of a C header too.  */
	      static const char *const orders[]
		= { "relaxed", "consume", "acquire", "release", "acq_rel",
		    "seq_cst" };
	      if (g->second->is_c_extern
		  && e->name.compare (0, 13, "memory_order_") == 0
		  && is_integer (g->second->type))
		for (int i = 0; i < 6; i++)
		  if (e->name.compare (13, std::string::npos, orders[i]) == 0)
		    return Value (build_int_cst (gcc_type (g->second->type),
						 i), g->second->type);
	      Value r (v, g->second->type);
	      r.lvalue = true;
	      r.is_mut = true;
	      return r;
	    }
	  if (e->name == "NULL")
	    return Value (null_pointer_node, bt.voidptr);
	  if (e->name == "EOF")
	    return Value (isize_cst (-1), bt.int_);
	  if (e->name == "errno")
	    return Value (build_call_n (rt ("__v_os_errno"), 0), bt.int_);
	  VType *xt = expected ? unalias (expected) : nullptr;
	  /* The streams of stdio.h are macros in some C libraries.  */
	  int stream = e->name == "stdin" ? 0 : e->name == "stdout" ? 1
		       : e->name == "stderr" ? 2 : -1;
	  if (stream >= 0 && xt
	      && (xt->kind == TK_VOIDPTR || xt->kind == TK_PTR))
	    return Value (fold_convert (gcc_type (expected),
					build_call_n (rt ("__v_c_stream"), 1,
						      isize_cst (stream))),
			  expected);
	  /* As V's documentation has it, a C global needs no declaration
	     where the context gives its type: `[4]u8(C.buffer)`.  A name
	     without lower case letters is one of a macro, as a rule.  */
	  bool lower = false;
	  for (char c : e->name)
	    lower = lower || ISLOWER (c);
	  if (lower && xt && !is_error (xt) && xt->kind != TK_VOID
	      && xt->kind != TK_INT_LIT && xt->kind != TK_FLOAT_LIT
	      && xt->kind != TK_NIL && xt->kind != TK_NONE
	      && !type_has_generic (xt))
	    {
	      GlobalInfo *ng = new GlobalInfo ();
	      ng->decl = new GlobalDecl ();
	      ng->decl->name = e->name;
	      ng->decl->loc = e->loc;
	      ng->mod = fc.mod;
	      ng->type = expected;
	      ng->is_c_extern = true;
	      ng->resolved = true;
	      ng->var = global_var_decl (e->name, gcc_type (expected), true);
	      comp.c_globals[e->name] = ng;
	      Value r (ng->var, expected);
	      r.lvalue = true;
	      r.is_mut = true;
	      return r;
	    }
	  error_at (e->loc, "unknown C symbol %<C.%s%>; declare it in V "
			    "first (for example %<fn C.%s(...)%> or "
			    "%<@[c_extern] __global %s type%>)",
		    e->name.c_str (), e->name.c_str (), e->name.c_str ());
	  return error_value ();
	}
      /* Module members.  */
      if (fc.file)
	{
	  FileScope &fs = file_scope (fc.file);
	  auto it = fs.aliases.find (a->name);
	  if (it != fs.aliases.end ())
	    return lookup_module_member (fc, it->second, e, e->name, expected);
	}
      /* A global named after its module is a value, whose fields a
	 selector reads, as with the official compiler; a constant is
	 not.  */
      if (fc.mod && (a->name == fc.mod->name) && !fc.lookup_var (a->name)
	  && !fc.mod->globals.count (a->name))
	{
	  if (find_const (fc.mod, e->name) || fc.mod->fns.count (e->name)
	      || fc.mod->globals.count (e->name))
	    return lookup_module_member (fc, fc.mod, e, e->name, expected);
	}
      /* Type.value / Type.static_method  */
      VType *t = nullptr;
      if (is_type_expr (fc, a, &t) && t)
	return lower_type_member (fc, t, e);
    }
  /* mod.Type.value / mod.Type.static_method  */
  if (a->kind == E_SELECTOR && a->a && a->a->kind == E_IDENT
      && !fc.lookup_var (a->a->name))
    {
      VType *t = nullptr;
      if (is_type_expr (fc, a, &t) && t)
	return lower_type_member (fc, t, e);
    }
  /* `x.y.z` on values; a shared field that a lock block locks, `lock
     x.f`, is reached through the shared struct X that holds it, as with
     the official compiler.  */
  Value obj;
  LocalVar *slv = a->kind == E_IDENT ? fc.lookup_var (a->name) : nullptr;
  if (slv && slv->is_shared && locked_shared (fc, a->name + "." + e->name))
    obj = apply_smartcast (fc, a, local_value (fc, slv));
  else
    obj = lower_expr (fc, a);
  if (!obj.ok ())
    return obj;
  /* The subject of a match branch of several variants.  */
  const std::vector<int> *vset = nullptr;
  {
    std::string vp;
    if (unalias (obj.type)->kind == TK_SUM && expr_path (e->a, vp))
      vset = fc.find_variant_set (vp);
  }
  Value f = field_access (fc, obj, e->name, e->loc, true, vset);
  if (f.ok ())
    {
      if (!check_visible_field (fc, obj.type, e->name, e->loc))
	return error_value ();
      report_field_deprecation (fc, obj.type, e->name, e->loc);
      if (!union_read_ok (fc, f, e->loc, union_upstream (obj.type)))
	return error_value ();
      f = shared_field_value (fc, e, f, false);
      if (!f.ok ())
	return f;
      return apply_smartcast (fc, e, f);
    }
  /* A method used as a value: bound method closure, which is kept where E
     is one of CLOSURE_SITES.  */
  bool found = false;
  auto site = fc.closure_sites.find (e);
  fc.closure_out = site != fc.closure_sites.end () ? site->second
		   : NULL_TREE;
  Value bm = bound_method_value (fc, obj, e, &found);
  fc.closure_out = NULL_TREE;
  if (found)
    return bm;
  return field_access (fc, obj, e->name, e->loc);
}

/* Whether E is a.first () or a.last (), which designate an element of
   A.  */

bool
first_last_call (Expr *e)
{
  return e->kind == E_CALL && e->args.empty () && e->a
	 && e->a->kind == E_SELECTOR && e->a->a
	 && (e->a->name == "first" || e->a->name == "last");
}

/* The static type of an lvalue expression, without generating code (used
   for expected types of assignments).  */

VType *
expr_static_type (FnCtx &fc, Expr *e)
{
  fc.push_stmts ();
  int saved_errors = errorcount;
  Value v;
  std::string path;
  if (e->kind == E_IDENT || e->kind == E_SELECTOR || e->kind == E_INDEX
      || (e->kind == E_PREFIX && e->op == T_STAR) || first_last_call (e)
      || (e->kind == E_COMPTIME_SELECTOR && e->b)
      || (e->kind == E_OR
	  && (e->or_kind != OR_BLOCK || block_exits (e->block))
	  && expr_path (e->a, path)))
    {
      /* Avoid diagnostics: lower quietly.  */
      if (e->kind == E_IDENT)
	{
	  LocalVar *lv = fc.lookup_var (e->name);
	  if (lv)
	    {
	      fc.pop_stmts ();
	      std::string path = e->name;
	      const SmartCast *c = fc.find_cast (path);
	      return c ? c->to : lv->type;
	    }
	}
      /* Only for the type: the checks of what the code does are made
	 when it is lowered for good.  */
      bool saved = fc.discard;
      fc.discard = true;
      v = lower_expr (fc, e);
      fc.discard = saved;
    }
  fc.pop_stmts ();
  (void) saved_errors;
  return v.ok () ? v.type : nullptr;
}

/* The type argument that T names.  As with the official compiler, an atomic
   function type is another type than the function type.  */

VType *
type_argument (FnCtx &fc, TypeRef *t)
{
  VType *r = fc.resolve (t);
  if (t->kind != TR_ATOMIC || is_error (r) || unalias (r)->kind != TK_FN)
    return r;
  static std::map<VType *, VType *> atomic_args;
  VType *&a = atomic_args[r];
  if (!a)
    {
      a = new VType ();
      a->kind = TK_ALIAS;
      a->elem = r;
      a->name = "atomic " + r->name;
      a->cname = "atomic_" + r->cname;
      a->mod = r->mod;
      a->atomic_arg = true;
    }
  return a;
}

/* The type that `typeof(E)`, written as a type at LOC, names in FC, as
   with the official compiler: that of E, which is not evaluated, an
   integer or a float literal being an int or an f64; null on errors.  */

VType *
typeof_type (FnCtx &fc, Expr *e, location_t loc)
{
  /* typeof(x).payload_type and the like.  */
  if (e->kind == E_SELECTOR && type_meta_name_p (e->name))
    {
      VType *t = comptime_type_expr (fc, e);
      if (!t)
	error_at (loc, "%qs names no type here", e->name.c_str ());
      return t;
    }
  fc.type_only++;
  fc.push_stmts ();
  Value v = lower_expr (fc, e);
  fc.pop_stmts ();
  fc.type_only--;
  if (!v.ok ())
    return nullptr;
  VType *t = default_literal (v).type;
  if (unalias (t)->kind == TK_VOID)
    {
      error_at (loc, "%<typeof%> of an expression without a value names "
		"no type");
      return nullptr;
    }
  return t;
}

/* The type of E, lowered quietly and thrown away, or null.  */

VType *
expr_type_quiet (FnCtx &fc, Expr *e)
{
  diagnostics::buffer quiet (*global_dc);
  diagnostics::buffer *saved_buf = global_dc->get_diagnostic_buffer ();
  global_dc->set_diagnostic_buffer (&quiet);
  fc.push_stmts ();
  bool saved_discard = fc.discard;
  fc.discard = true;
  Value v = lower_expr (fc, e);
  fc.discard = saved_discard;
  fc.pop_stmts ();
  global_dc->clear_diagnostic_buffer (quiet);
  global_dc->set_diagnostic_buffer (saved_buf);
  return v.ok () && !is_error (v.type) ? v.type : nullptr;
}

/* Whether E is of a pointer type, found quietly.  */

static bool
expr_is_pointer_quiet (FnCtx &fc, Expr *e)
{
  VType *t = expr_type_quiet (fc, e);
  return t && (unalias (t)->kind == TK_PTR
	       || unalias (t)->kind == TK_VOIDPTR);
}

/* The operands A and B of the infix expression E, of which EXPECTED is
   expected, each typed by the other as with the official compiler.  */

static void infix_operands_1 (FnCtx &fc, Expr *e, VType *expected,
			      Value &a, Value &b);

void
infix_operands (FnCtx &fc, Expr *e, VType *expected, Value &a, Value &b)
{
  /* An option that `!= none` narrows is compared with none as it is
     declared, as with the official compiler.  */
  std::string saved_uncast = fc.uncast_path;
  if ((e->op == T_EQ || e->op == T_NE)
      && (strip_parens (e->a)->kind == E_NONE
	  || strip_parens (e->b)->kind == E_NONE))
    {
      Expr *o = strip_parens (e->a)->kind == E_NONE ? strip_parens (e->b)
						     : strip_parens (e->a);
      std::string opath;
      if (expr_path (o, opath) && fc.find_cast (opath))
	for (auto &sc : fc.scopes)
	  for (auto &c : sc.casts)
	    if (c.path == opath && unalias (c.from)->kind == TK_OPTION)
	      fc.uncast_path = opath;
    }
  infix_operands_1 (fc, e, expected, a, b);
  fc.uncast_path = saved_uncast;
}

static void
infix_operands_1 (FnCtx &fc, Expr *e, VType *expected, Value &a, Value &b)
{
  /* `.read | .write` where a flag enum is expected.  As with the
     official compiler, a shorthand on the left of a comparison, as in
     `.on == status`, takes the type of the right operand.  */
  VType *a_want = expected && unalias (expected)->kind == TK_ENUM
		  ? expected : nullptr;
  Expr *la = strip_parens (e->a);
  if (!a_want
      && (la->kind == E_ENUM_VAL || la->kind == E_IF || la->kind == E_MATCH)
      && e->b->kind != E_ENUM_VAL
      && (e->op == T_EQ || e->op == T_NE || e->op == T_PIPE
	  || e->op == T_AMP || e->op == T_CARET))
    {
      /* Only an enum, or a reference or an option of one.  */
      VType *bt0 = expr_type_quiet (fc, e->b);
      VType *bu = bt0 ? unalias (bt0) : nullptr;
      if (bu && (bu->kind == TK_PTR || bu->kind == TK_OPTION))
	bu = unalias (bu->elem);
      if (bu && bu->kind == TK_ENUM)
	a_want = bt0;
    }
  /* As V's documentation has it, an array or a map literal compared with
     `==` or `!=` takes the element or value type of the other operand,
     also where it is on the left: `[1, 2] == items` of `[]i32` items.  */
  if (!a_want && (la->kind == E_ARRAY_LIT || la->kind == E_MAP_LIT)
      && (e->op == T_EQ || e->op == T_NE))
    {
      VType *bt0 = expr_type_quiet (fc, e->b);
      VType *bu = bt0 ? unalias (bt0) : nullptr;
      if (bu
	  && (la->kind == E_ARRAY_LIT ? !la->flag && bu->kind == TK_ARRAY
	      : bu->kind == TK_MAP))
	a_want = bt0;
    }
  /* `&f == p` of a function F and a voidptr P: F, as with the official
     compiler (see lower_prefix).  */
  if (!a_want && la->kind == E_PREFIX && la->op == T_AMP
      && (e->op == T_EQ || e->op == T_NE))
    {
      VType *bt0 = expr_type_quiet (fc, e->b);
      if (bt0 && unalias (bt0)->kind == TK_VOIDPTR)
	a_want = bt0;
    }
  /* A call of a generic function whose arguments do not give its type
     arguments, also after a sign and the like, is of the type of the other
     operand, as with the official compiler, or of that which is expected
     of a shift.  */
  auto generic_operand = [&] (Expr *x) {
    x = strip_parens (x);
    while (x && x->kind == E_PREFIX && x->op != T_AMP && x->op != T_STAR
	   && x->op != T_ARROW)
      x = strip_parens (x->a);
    return x && generic_call_p (fc, x);
  };
  bool shift = e->op == T_SHL || e->op == T_SHR || e->op == T_USHR;
  if (!a_want && generic_operand (e->a))
    {
      if (e->op == T_AND || e->op == T_OR)
	a_want = bt.bool_;
      else if (shift)
	a_want = expected;
      else if (!generic_operand (e->b))
	a_want = expr_type_quiet (fc, e->b);
      if (!a_want || a_want->kind == TK_INT_LIT || a_want->kind == TK_FLOAT_LIT)
	a_want = expected;
    }
  a = lower_expr (fc, e->a, a_want);
  /* As with the official compiler, the left operand is evaluated before
     the right one.  */
  if (a.ok () && a.t && TREE_SIDE_EFFECTS (a.t) && !a.lvalue && !fc.discard
      && a.type->kind != TK_VOID)
    a.t = save_to_tmp (fc, a.t);
  /* Also a place that the right operand may change, `v - f(mut v)`: its
     value before.  */
  else if (a.ok () && a.t && a.lvalue && !fc.discard && !fc.type_only
	   && a.type->kind != TK_VOID && may_change_state (e->b))
    {
      tree tmp = fc.tmp (TREE_TYPE (a.t));
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, a.t));
      a.t = tmp;
      a.lvalue = false;
    }
  VType *want = nullptr;
  if (a.ok ())
    {
      want = a.type;
      if (want->kind == TK_INT_LIT || want->kind == TK_FLOAT_LIT)
	want = expected && is_numeric (expected) ? expected : nullptr;
      /* As with the official compiler, float literals fold as a whole,
	 which then converts to what is expected: f32(1.3) == 1.2 + 0.1.  */
      if (a.type->kind == TK_FLOAT_LIT)
	want = nullptr;
      /* As V's documentation has it, arithmetic on integer literals and
	 the constants declared with them is done on integers also where a
	 float is expected: 64 / 5 gives 12.  */
      if (a.type->kind == TK_INT_LIT && want && is_float (want))
	want = nullptr;
      if (e->b->kind == E_ENUM_VAL)
	want = a.type;
      if (e->op == T_SHL || e->op == T_SHR || e->op == T_USHR)
	want = nullptr;
      /* What is added to a pointer, or taken from it, is an integer,
	 unless it is another pointer.  */
      if ((e->op == T_PLUS || e->op == T_MINUS)
	  && (unalias (a.type)->kind == TK_PTR
	      || unalias (a.type)->kind == TK_VOIDPTR)
	  && !(e->op == T_MINUS && expr_is_pointer_quiet (fc, e->b)))
	want = nullptr;
      if (!want && generic_operand (e->b))
	want = bt.int_;
    }
  /* In arithmetic, a literal is not of the alias that the type of the other
     operand is, as that of two values of the alias is the alias (see
     arith_type).  */
  bool arith = e->op == T_PLUS || e->op == T_MINUS || e->op == T_STAR
	       || e->op == T_SLASH || e->op == T_PERCENT || e->op == T_AMP
	       || e->op == T_PIPE || e->op == T_CARET || e->op == T_POW;
  auto number_alias = [&] (VType *t) {
    return arith && t && t->kind == TK_ALIAS
	   && (unalias (t)->kind == TK_INT || unalias (t)->kind == TK_FLOAT);
  };
  if (number_alias (want))
    {
      VType *lt = expr_type_quiet (fc, e->b);
      want = lt && (lt->kind == TK_INT_LIT || lt->kind == TK_FLOAT_LIT)
	     ? nullptr : unalias (want);
    }
  b = lower_expr (fc, e->b, want);
  if (a.ok () && b.ok () && !number_alias (b.type)
      && (a.type->kind == TK_INT_LIT || a.type->kind == TK_FLOAT_LIT)
      && b.ok ()
      && b.type->kind != TK_INT_LIT && b.type->kind != TK_FLOAT_LIT
      && is_numeric (b.type)
      && e->op != T_SHL && e->op != T_SHR && e->op != T_USHR)
    a = lower_expr (fc, e->a, b.type);
  /* An integer literal, or a constant declared with one, that the
     integer of the other operand of an arithmetic operation, narrower
     than 32 bits, cannot hold stays a literal, which makes it an operation
     of ints, as with the official compiler.  */
  if (a.ok () && b.ok ()
      && (e->op == T_PLUS || e->op == T_MINUS || e->op == T_STAR
	  || e->op == T_SLASH || e->op == T_PERCENT || e->op == T_AMP
	  || e->op == T_PIPE || e->op == T_CARET))
    {
      auto int_lit_expr = [] (Expr *x) {
	x = strip_parens (x);
	if (x->kind == E_PREFIX && x->op == T_MINUS && x->a)
	  x = strip_parens (x->a);
	return x->kind == E_INT || x->kind == E_IDENT
	       || (x->kind == E_SELECTOR && x->a && x->a->kind == E_IDENT);
      };
      auto widen = [&] (Expr *x, Value &side, const Value &other) {
	VType *ou = unalias (other.type);
	if (!int_lit_expr (x) || ou->kind != TK_INT || ou->bits >= 32
	    || ou->is_rune)
	  return;
	Value raw = lower_expr (fc, x, nullptr);
	if (raw.ok () && raw.type->kind == TK_INT_LIT
	    && TREE_CODE (raw.t) == INTEGER_CST
	    && !int_fits_type_p (raw.t, gcc_type (other.type)))
	  side = raw;
      };
      widen (e->b, b, a);
      widen (e->a, a, b);
    }
  /* As V's documentation has it, comparing a reference to an enum with an
     enum value reads the referenced value.  */
  if ((e->op == T_EQ || e->op == T_NE) && a.ok () && b.ok ())
    {
      auto enum_ref = [] (VType *x) {
	VType *u = unalias (x);
	return u->kind == TK_PTR && unalias (u->elem)->kind == TK_ENUM;
      };
      if (enum_ref (a.type) && unalias (b.type)->kind == TK_ENUM)
	a = deref (a);
      else if (enum_ref (b.type) && unalias (a.type)->kind == TK_ENUM)
	b = deref (b);
    }
}

/* ---------------------------------------------------------------------
   Indexing.  */

tree
array_data_ptr (tree arr, VType *elem)
{
  return fold_convert (build_pointer_type (gcc_type (elem)),
		       arr_field (arr, "data"));
}

/* KIND, for the message: 0 array read, 1 array write, 2 fixed array,
   3 string; with 16, an index of a 64-bit unsigned type, which the
   messages of fixed arrays and strings show unsigned.  */

static int
unsigned_index (tree idx)
{
  tree t = TREE_TYPE (idx);
  return INTEGRAL_TYPE_P (t) && TYPE_UNSIGNED (t) && TYPE_PRECISION (t) >= 64
	 ? 16 : 0;
}

/* The index or length I, of any integer type, as an int.  One that an int
   cannot hold becomes the least int, which is out of range everywhere; the
   official compiler cuts it off.  */

tree
index_int (FnCtx &fc, tree i)
{
  tree it = v_int_type (), t = TREE_TYPE (i);
  if (flag_v_issue_compatible || !INTEGRAL_TYPE_P (t)
      || TYPE_PRECISION (t) <= TYPE_PRECISION (it))
    return fold_convert (it, i);
  i = fold (i);
  if (TREE_CODE (i) != INTEGER_CST)
    i = save_to_tmp (fc, i);
  tree c = fold_convert (it, i);
  return fold_build3 (COND_EXPR, it,
		      fold_build2 (EQ_EXPR, boolean_type_node,
				   fold_convert (t, c), i),
		      c, TYPE_MIN_VALUE (it));
}

/* V, at LOC, converted to the int that an index, a bound or a length is.  */

Value
index_value (FnCtx &fc, Value v, location_t loc)
{
  if (v.ok () && is_integer (v.type)
      && TYPE_PRECISION (TREE_TYPE (v.t)) > TYPE_PRECISION (v_int_type ()))
    return Value (index_int (fc, v.t), bt.int_);
  return convert_to (fc, v, bt.int_, loc);
}

/* The index I of a#[i] into a value of length LEN: as with the official
   compiler, a negative one counts from the end.  */

tree
gated_index (FnCtx &fc, tree i, tree len)
{
  tree t = TREE_TYPE (i);
  if (INTEGRAL_TYPE_P (t) && TYPE_UNSIGNED (t))
    return i;
  tree vi = save_to_tmp (fc, index_int (fc, i));
  return build3 (COND_EXPR, v_int_type (),
		 build2 (LT_EXPR, boolean_type_node, vi, isize_cst (0)),
		 fold_build2 (PLUS_EXPR, v_int_type (), vi,
			      fold_convert (v_int_type (), len)),
		 vi);
}

static tree
bounds_check (tree idx, tree len, location_t loc, int kind = 0)
{
  tree it = TREE_TYPE (len);
  tree i = fold_convert (it, idx);
  tree bad = build2 (TRUTH_ORIF_EXPR, boolean_type_node,
		     build2 (LT_EXPR, boolean_type_node, i,
			     build_int_cst (it, 0)),
		     build2 (GE_EXPR, boolean_type_node, i, len));
  tree call = build_call_n (rt ("__v_panic_index"), 3,
			    fold_convert (v_int_type (), idx),
			    fold_convert (v_int_type (), len),
			    build_int_cst (integer_type_node, kind));
  SET_EXPR_LOCATION (call, loc);
  return build3 (COND_EXPR, void_type_node,
		 build_call_expr (builtin_decl_explicit (BUILT_IN_EXPECT), 2,
				  fold_convert (long_integer_type_node, bad),
				  build_int_cst (long_integer_type_node, 0)),
		 call, build_empty_stmt (loc));
}

Value
index_array (FnCtx &fc, Value arr, Value idx, location_t loc, bool check,
	     bool store)
{
  VType *t = unalias (arr.type);
  tree a = arr.lvalue ? arr.t : save_to_tmp (fc, arr.t);
  tree i = save_to_tmp (fc, index_int (fc, idx.t));
  if (check && flag_bounds_check && fc.unsafe_depth == 0)
    fc.add (bounds_check (i, arr_field (a, "len"), loc, store ? 1 : 0));
  tree egt = gcc_type (t->elem);
  tree p = fold_build_pointer_plus (array_data_ptr (a, t->elem),
				    fold_build2 (MULT_EXPR, sizetype,
						 fold_convert (sizetype, i),
						 TYPE_SIZE_UNIT (egt)));
  Value r (build_simple_mem_ref (p), t->elem);
  r.lvalue = true;
  r.is_mut = arr.is_mut;
  return r;
}

/* The name of T as V's run-time messages write it: with its module for
   the types that programs declare.  */

std::string
qualified_type_name (VType *t)
{
  if (!t)
    return "void";
  bool user = t->kind == TK_STRUCT || t->kind == TK_ENUM || t->kind == TK_SUM
	      || t->kind == TK_ALIAS || t->kind == TK_IFACE;
  if (user && t->mod && t->mod != comp.builtin && !t->mod->name.empty ()
      && t->name.find ('.') == std::string::npos && !t->is_c)
    return t->mod->name + "." + t->name;
  return t->name;
}

static Value
lower_slice (FnCtx &fc, Value base, Expr *range, bool gated, location_t loc)
{
  VType *t = unalias (base.type);
  tree lo = NULL_TREE, hi = NULL_TREE;
  if (range->a)
    {
      Value v = lower_expr (fc, range->a, bt.int_);
      v = index_value (fc, v, loc);
      if (!v.ok ())
	return error_value ();
      lo = v.t;
      /* As with the official compiler, the bounds are evaluated from left
	 to right.  */
      if (range->b && TREE_SIDE_EFFECTS (lo) && !fc.discard)
	lo = save_to_tmp (fc, lo);
    }
  if (range->b)
    {
      Value v = lower_expr (fc, range->b, bt.int_);
      v = index_value (fc, v, loc);
      if (!v.ok ())
	return error_value ();
      hi = v.t;
    }
  if (t->kind == TK_STRING)
    {
      tree s = save_to_tmp (fc, base.t);
      if (gated)
	return Value (build_call_n (rt ("__v_string_slice_gated"), 5, s,
				    lo ? lo : isize_cst (0),
				    hi ? hi : isize_cst (0),
				    build_int_cst (integer_type_node, lo != 0),
				    build_int_cst (integer_type_node, hi != 0)),
		      bt.string);
      return Value (build_call_n (rt ("__v_string_slice"), 3, s,
				  lo ? lo : isize_cst (0),
				  hi ? hi : str_field (s, "len")), bt.string);
    }
  if (t->kind == TK_FIXED && fc.slice_view)
    {
      /* A slice that is written to refers to the fixed array.  Growing it
	 detaches it, as for any slice.  */
      fc.slice_view = false;
      tree addr = addr_of (fc, base);
      tree at_g = gcc_array_type ();
      vec<constructor_elt, va_gc> *ce = NULL;
      CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "data"),
			      fold_convert (ptr_type_node, addr));
      CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "len"),
			      isize_cst (t->len));
      CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "cap"),
			      isize_cst (t->len));
      CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "element_size"),
			      elem_size_tree (t->elem));
      tree tmp = fc.tmp (at_g);
      fc.add (build2 (MODIFY_EXPR, at_g, tmp, build_constructor (at_g, ce)));
      base = Value (tmp, array_of (t->elem));
      t = unalias (base.type);
    }
  else if (t->kind == TK_FIXED)
    {
      /* Slicing a fixed array copies it into a dynamic array.  */
      tree addr = addr_of (fc, base);
      VType *at = array_of (t->elem);
      tree tmp = fc.tmp (gcc_array_type ());
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp,
		      build_call_n (rt ("__v_array_from"), 4,
				    isize_cst (t->len), elem_size_tree (t->elem),
				    fold_convert (ptr_type_node, addr),
				    build_int_cst (integer_type_node,
						   !type_contains_pointers
						     (t->elem)))));
      base = Value (tmp, at);
      t = at;
    }
  if (t->kind == TK_ARRAY)
    {
      tree a = save_to_tmp (fc, base.t);
      tree es = elem_size_tree (t->elem);
      if (gated)
	return Value (build_call_n (rt ("__v_array_slice_gated"), 6, a,
				    lo ? lo : isize_cst (0),
				    hi ? hi : isize_cst (0),
				    build_int_cst (integer_type_node, lo != 0),
				    build_int_cst (integer_type_node, hi != 0),
				    es), base.type);
      return Value (build_call_n (rt ("__v_array_slice"), 4, a,
				  lo ? lo : isize_cst (0),
				  hi ? hi : arr_field (a, "len"), es),
		    base.type);
    }
  error_at (loc, "cannot slice a value of type %qs", base.type->name.c_str ());
  return error_value ();
}

/* Refuse outside unsafe to read a value of the map type MT that is a
   reference or an interface without or {}: the value of a missing key
   would be null.  The official V compiler only warns about references.
   Returns false after reporting an error.  */

static bool
pointer_map_read_ok (FnCtx &fc, VType *mt, location_t loc)
{
  if (unalias (mt)->kind != TK_MAP || fc.unsafe_depth > 0 || fc.discard
      || translated_code (fc))
    return true;
  VType *vt = unalias (mt->elem2);
  if (vt->kind != TK_PTR && vt->kind != TK_IFACE)
    return true;
  return !unsafe_rule (fc, loc, vt->kind == TK_PTR ? Upstream::warning
		       : Upstream::none, "accessing %s map value requires "
		       "an %<or {}%> block outside %<unsafe%>",
		       vt->kind == TK_PTR ? "a pointer" : "an interface");
}

/* For E, an index expression of a type that overloads `[]' or `[]=' with
   the method OV, whose first parameter is SliceIndex or []SliceIndex,
   that argument, *OUT: of each part of the index, `t[1..3, ..]' say,
   `is_range', `low', `high', `has_low' and `has_high' for a range,
   and `value' for an index.  False where OV takes neither.  */

bool
slice_index_arg (FnCtx &fc, FnInfo *ov, Expr *e, Value &out)
{
  resolve_fn (ov);
  VType *si = comp.builtin && comp.builtin->types.count ("SliceIndex")
	      ? comp.builtin->types["SliceIndex"] : nullptr;
  VType *pt = ov->params.empty () ? nullptr : unalias (ov->params[0]);
  bool many = si && pt && pt->kind == TK_ARRAY
	      && unalias (pt->elem) == unalias (si);
  bool one = si && pt && pt == unalias (si);
  if (many || (one && e->args.empty ()))
    {
      VType *usi = unalias (si);
      resolve_struct (usi);
      tree sg = gcc_type (si);
      std::vector<Expr *> parts;
      parts.push_back (e->b);
      for (auto *x : e->args)
	parts.push_back (x);
      std::vector<tree> elems;
      for (auto *p : parts)
	{
	  vec<constructor_elt, va_gc> *ce = NULL;
	  auto set = [&] (const char *name, tree v) {
	    for (auto &f : usi->st->fields)
	      if (f.name == name)
		CONSTRUCTOR_APPEND_ELT (ce, f.field,
					fold_convert (TREE_TYPE (f.field),
						      v));
	  };
	  auto ival = [&] (Expr *x) -> tree {
	    Value v = convert_to (fc, lower_expr (fc, x, bt.int_),
				  bt.int_, x->loc);
	    return v.ok () ? v.t : isize_cst (0);
	  };
	  if (p->kind == E_RANGE)
	    {
	      set ("is_range", boolean_true_node);
	      if (p->a)
		{
		  set ("low", ival (p->a));
		  set ("has_low", boolean_true_node);
		}
	      if (p->b)
		{
		  set ("high", ival (p->b));
		  set ("has_high", boolean_true_node);
		}
	    }
	  else
	    set ("value", ival (p));
	  elems.push_back (build_constructor (sg, ce));
	}
      out = many ? make_array_from (fc, array_of (si), elems)
		 : Value (elems[0], si);
      return true;
    }
  return false;
}

static Value lower_index (FnCtx &fc, Expr *e, bool want_lvalue);

/* The element E of an array of shared values itself: its shared block,
   which a lock block locks.  */

Value
lower_shared_element (FnCtx &fc, Expr *e)
{
  return lower_index (fc, e, true);
}

static Value
lower_index (FnCtx &fc, Expr *e, bool want_lvalue)
{
  Value base = want_lvalue ? lower_lvalue (fc, e->a) : lower_expr (fc, e->a);
  if (!base.ok ())
    return error_value ();
  /* As with the official compiler, what is indexed is evaluated before the
     index.  */
  if (!want_lvalue && !base.lvalue && base.t && TREE_SIDE_EFFECTS (base.t)
      && !fc.discard)
    base.t = save_to_tmp (fc, base.t);
  else if (base.lvalue && base.t && TREE_SIDE_EFFECTS (base.t)
	   && !fc.discard)
    {
      /* A place that a call gives, `f().items` or `(*f())[i] = x`: where
	 it is, which the call gives once.  But the index may replace the sum
	 or the option that holds the place: then it is a copy, which has the
	 elements too, or one that is checked after the index.  */
      VType *bu = unalias (base.type);
      bool replaced = base.held_in && !flag_v_issue_compatible
		      && may_change_state (e->b);
      if (replaced && (bu->kind == TK_ARRAY || bu->kind == TK_STRING
		       || (bu->kind == TK_MAP && !want_lvalue)))
	base.t = save_to_tmp (fc, base.t);
      else if (!replaced)
	base.t = build_simple_mem_ref (save_to_tmp (fc, addr_of (fc, base)));
    }
  /* Auto dereference pointers to arrays/maps/strings (not raw pointers).  */
  while (unalias (base.type)->kind == TK_PTR)
    {
      VType *pe = unalias (unalias (base.type)->elem);
      /* As with the official compiler, only a parameter that refers to a
	 fixed array is indexed as the array is: indexes of other
	 references to one are those of pointers, for unsafe code, which
	 gives the elements of the array all the same, but for a global that
	 starts out as `&Alias{...}` of an alias of an alias, which gives the
	 array.  */
      if (pe->kind == TK_FIXED && !(e->b && e->b->kind == E_RANGE))
	{
	  Expr *bx = strip_parens (e->a);
	  LocalVar *blv = bx->kind == E_IDENT ? fc.lookup_var (bx->name)
			  : nullptr;
	  if (fc.unsafe_depth == 0 && !translated_code (fc)
	      && !(blv && (blv->is_param || blv->captured)))
	    break;
	  VType *ae = unalias (base.type)->elem;
	  GlobalInfo *bg = flag_v_issue_compatible && fc.unsafe_depth > 0
			   && !blv && bx->kind == E_IDENT && fc.mod
			   ? find_global (fc.mod, bx->name) : nullptr;
	  Expr *bi = bg && bg->decl ? strip_parens (bg->decl->value) : nullptr;
	  if (bi && bi->kind == E_PREFIX && bi->op == T_AMP && bi->a
	      && bi->a->type && ae->kind == TK_ALIAS && ae->elem
	      && ae->elem->kind == TK_ALIAS)
	    {
	      base = Value (fold_convert (gcc_type (ptr_to (ae->elem)),
					  base.t), ptr_to (ae->elem));
	      break;
	    }
	}
      /* Nor is another reference to an array or a map indexed as that is
	 outside unsafe code.  */
      if ((pe->kind == TK_ARRAY || pe->kind == TK_MAP)
	  && !(e->b && e->b->kind == E_RANGE)
	  && fc.unsafe_depth == 0 && !translated_code (fc))
	{
	  Expr *bx = strip_parens (e->a);
	  LocalVar *blv = bx->kind == E_IDENT ? fc.lookup_var (bx->name)
			  : nullptr;
	  if (!blv || !blv->is_param)
	    break;
	}
      /* As with the official compiler, `p[i]` of a `p &string` is the i-th
	 of several strings, as with other pointers, and only `p[a..b]` a
	 part of the string.  */
      if (pe->kind == TK_ARRAY || pe->kind == TK_MAP || pe->kind == TK_FIXED
	  || (pe->kind == TK_STRING && is_slice_expr (e))
	  || pe->kind == TK_PTR)
	{
	  if (pe->kind == TK_PTR && fc.unsafe_depth)
	    break;
	  base = deref_place (base);
	}
      else
	break;
    }
  VType *t = unalias (base.type);
  /* As with the official V compiler, a negative literal does not index an
     array, a string or a pointer (a#[-1..] slices from the end), but for
     a pointer in a translated file, as in C.  */
  if (!e->flag && e->b && e->b->kind == E_PREFIX && e->b->op == T_MINUS
      && e->b->a && e->b->a->kind == E_INT
      && (t->kind == TK_ARRAY || t->kind == TK_FIXED || t->kind == TK_STRING
	  || (t->kind == TK_PTR && !translated_code (fc))))
    {
      error_at (e->b->loc, "negative index %<-%s%>", e->b->a->name.c_str ());
      return error_value ();
    }
  /* `t[1..3, ..]`: an overloaded [] taking SliceIndex or []SliceIndex.  */
  if ((t->kind == TK_STRUCT || base.type->kind == TK_ALIAS) && !want_lvalue)
    if (FnInfo *ov = find_method (base.type, "[]", nullptr))
      {
	Value idx;
	if (slice_index_arg (fc, ov, e, idx))
	  {
	    std::vector<Value> args;
	    args.push_back (idx);
	    return call_method_value (fc, ov, base, args, e->loc);
	  }
      }
  /* Several parts only for such an overload, as with the official
     compiler.  */
  if (!e->args.empty ())
    {
      if ((t->kind == TK_STRUCT || base.type->kind == TK_ALIAS)
	  && find_method (base.type, "[]", nullptr))
	error_at (e->args[0]->loc, "multi-index expressions on overloaded "
		  "%<[]%> require a %<[]SliceIndex%> parameter");
      else
	error_at (e->args[0]->loc, "index expression accepts one index, "
		  "got %wu", (unsigned HOST_WIDE_INT) e->args.size () + 1);
      return error_value ();
    }
  if (e->b && e->b->kind == E_RANGE)
    {
      /* A slice as a place, whose elements are written to, as in
	 `a[1..][0] = x`, refers to the array, as V's documentation has it,
	 which may be written to as much as the array.  */
      if (want_lvalue)
	{
	  bool saved = fc.slice_view;
	  fc.slice_view = true;
	  Value v = lower_slice (fc, base, e->b, e->flag, e->loc);
	  fc.slice_view = saved;
	  if (!v.ok ())
	    return v;
	  tree tmp = fc.tmp (TREE_TYPE (v.t));
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, v.t));
	  Value r (tmp, v.type);
	  r.lvalue = true;
	  r.is_mut = base.is_mut;
	  return r;
	}
      return lower_slice (fc, base, e->b, e->flag, e->loc);
    }
  /* Operator overloading [] on structs and aliases.  */
  if (t->kind == TK_STRUCT || base.type->kind == TK_ALIAS)
    {
      FnInfo *ov = find_method (base.type, "[]", nullptr);
      if (ov)
	{
	  resolve_fn (ov);
	  Value idx = lower_expr (fc, e->b, ov->params.empty () ? nullptr
						: ov->params[0]);
	  std::vector<Value> args;
	  args.push_back (idx);
	  Value r = call_method_value (fc, ov, base, args, e->loc);
	  /* Where a place is wanted, as for the receiver of a method, the
	     value that [] gives, which cannot be changed.  */
	  if (want_lvalue && r.ok () && unalias (r.type)->kind != TK_VOID)
	    {
	      tree tmp = fc.tmp_for (r.type);
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, r.t));
	      r = Value (tmp, r.type);
	      r.lvalue = true;
	      r.is_mut = false;
	    }
	  return r;
	}
    }
  switch (t->kind)
    {
    case TK_ARRAY:
      {
	Value idx = lower_expr (fc, e->b, bt.int_);
	if (!idx.ok ())
	  return error_value ();
	if (!index_type_ok (fc, idx, e->b->loc))
	  {
	    return error_value ();
	  }
	if (e->flag)
	  {
	    if (!base.lvalue)
	      base.t = save_to_tmp (fc, base.t);
	    idx = Value (gated_index (fc, idx.t, arr_field (base.t, "len")),
			 bt.int_);
	  }
	return index_array (fc, base, idx, e->loc, true, want_lvalue);
      }
    case TK_FIXED:
      {
	Value idx = lower_expr (fc, e->b, bt.int_);
	if (!idx.ok () || !index_type_ok (fc, idx, e->b->loc))
	  return error_value ();
	tree a = base.lvalue ? base.t : save_to_tmp (fc, base.t);
	tree i = idx.t;
	if (e->flag)
	  i = fold (gated_index (fc, i, isize_cst (t->len)));
	if (!tree_fits_shwi_p (i))
	  {
	    int kind = 2 | unsigned_index (i);
	    i = save_to_tmp (fc, index_int (fc, i));
	    if (flag_bounds_check && fc.unsafe_depth == 0)
	      fc.add (bounds_check (i, isize_cst (t->len), e->loc, kind));
	  }
	else if (tree_to_shwi (i) < 0 || tree_to_shwi (i) >= t->len)
	  error_at (e->loc, "index %wd out of range for %qs",
		    tree_to_shwi (i), t->name.c_str ());
	Value r (build4 (ARRAY_REF, gcc_type (t->elem), a,
			 fold_convert (v_int_type (), i), NULL_TREE,
			 NULL_TREE), t->elem);
	r.lvalue = true;
	r.is_mut = base.is_mut;
	r.sum_payload = base.sum_payload;
	r.held_in = base.held_in;
	return r;
      }
    case TK_STRING:
      {
	Value idx = lower_expr (fc, e->b, bt.int_);
	if (!idx.ok () || !index_type_ok (fc, idx, e->b->loc))
	  return error_value ();
	if (want_lvalue && fc.unsafe_depth == 0 && !fc.lvalue_for_read)
	  {
	    error_at (e->loc, "cannot assign to %<s[i]%> since V strings are "
			      "immutable");
	    return error_value ();
	  }
	tree s = save_to_tmp (fc, base.t);
	int kind = 3 | unsigned_index (idx.t);
	if (e->flag)
	  idx.t = gated_index (fc, idx.t, str_field (s, "len"));
	tree i = save_to_tmp (fc, index_int (fc, idx.t));
	if (flag_bounds_check && fc.unsafe_depth == 0)
	  fc.add (bounds_check (i, str_field (s, "len"), e->loc, kind));
	tree p = fold_build_pointer_plus (str_field (s, "str"),
					  fold_convert (sizetype, i));
	Value r (build_simple_mem_ref (p), bt.u8);
	r.lvalue = true;
	return r;
      }
    case TK_MAP:
      {
	bool field_write = fc.field_write;
	fc.field_write = false;
	Value key;
	{
	  OtherPlaces others (fc);
	  key = lower_expr (fc, e->b, t->elem);
	}
	fc.field_write = field_write;
	key = map_key_value (fc, key, t->elem, e->b->loc);
	if (!key.ok ())
	  return error_value ();
	/* As with the official compiler, a write to a field of a value in
	   a map of maps looks the outer maps up: a missing key there makes
	   it change a map of its own, which is then dropped.  */
	if (want_lvalue && field_write && unalias (t->elem2)->kind == TK_MAP)
	  {
	    VType *mt = unalias (t->elem2);
	    tree kp = map_key_ptr (fc, key, t->elem);
	    tree p = save_to_tmp (fc, build_call_n (rt ("__v_map_get"), 2,
						    base.t, kp));
	    tree mgt = gcc_type (t->elem2);
	    tree own = fc.tmp (mgt);
	    v_mark_addressable (own);
	    tree pt = build_pointer_type (mgt);
	    tree q = fc.tmp (pt);
	    tree fresh = build_call_n (rt ("__v_map_new"), 3,
				       elem_size_tree (mt->elem),
				       elem_size_tree (mt->elem2),
				       build_int_cst (integer_type_node,
						      unalias (mt->elem)->kind
						      == TK_STRING));
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (NE_EXPR, boolean_type_node, p,
				    null_pointer_node),
			    build2 (MODIFY_EXPR, pt, q, fold_convert (pt, p)),
			    build2 (COMPOUND_EXPR, pt,
				    build2 (MODIFY_EXPR, mgt, own,
					    fold_convert (mgt, fresh)),
				    build2 (MODIFY_EXPR, pt, q,
					    build_fold_addr_expr (own)))));
	    Value r (build_simple_mem_ref (q), t->elem2);
	    r.lvalue = true;
	    r.is_mut = base.is_mut || !base.lvalue;
	    return r;
	  }
	if (want_lvalue && fc.lvalue_for_read && !fc.receiver_changes)
	  return map_read_place (fc, base, key, e->loc);
	if (want_lvalue)
	  return map_lvalue (fc, base, key, e->loc);
	if (!pointer_map_read_ok (fc, t, e->loc))
	  return error_value ();
	bool found;
	return map_get (fc, base, key, e->loc, &found);
      }
    case TK_PTR:
    case TK_VOIDPTR:
      {
	if (fc.unsafe_depth == 0)
	  {
	    /* The official compiler misses that of a `&string` parameter.  */
	    Expr *px = strip_parens (e->a);
	    LocalVar *plv = px && px->kind == E_IDENT
			    ? fc.lookup_var (px->name) : nullptr;
	    bool missed = plv && plv->is_param && t->kind == TK_PTR
			  && unalias (t->elem)->kind == TK_STRING;
	    if (unsafe_rule (fc, e->loc, missed ? Upstream::none
					 : unless_generic (fc, Upstream::error),
			     "pointer indexing is only allowed in "
			     "%<unsafe%> blocks"))
	      return error_value ();
	  }
	VType *et = t->kind == TK_PTR ? t->elem : bt.u8;
	Value idx = lower_expr (fc, e->b, bt.int_);
	if (!idx.ok () || !index_type_ok (fc, idx, e->b->loc))
	  return error_value ();
	tree egt = gcc_type (et);
	tree pt = build_pointer_type (egt);
	tree p = fold_build_pointer_plus (fold_convert (pt, base.t),
					  fold_build2 (MULT_EXPR, sizetype,
						       fold_convert (sizetype,
								     idx.t),
						       TYPE_SIZE_UNIT (egt)));
	Value r (build_simple_mem_ref (p), et);
	r.lvalue = true;
	r.is_mut = true;
	return r;
      }
    default:
      break;
    }
  error_at (e->loc, "cannot index a value of type %qs",
	    base.type->name.c_str ());
  return error_value ();
}

/* ---------------------------------------------------------------------
   Lvalues and assignment.  */

static Value index_base (FnCtx &fc, Expr *ix);

static Value lower_lvalue_1 (FnCtx &fc, Expr *e);

Value
lower_lvalue (FnCtx &fc, Expr *e)
{
  Value r = lower_lvalue_1 (fc, e);
  if (!r.src)
    r.src = e;
  return r;
}

static Value
lower_lvalue_1 (FnCtx &fc, Expr *e)
{
  bool union_store = fc.union_store;
  fc.union_store = false;
  /* What a single read of a shared map gives is the receiver of a method,
     or what holds it, too: a copy, which a `mut` method does not take.  */
  if (fc.lvalue_for_read && !fc.discard)
    if (Expr *m = self_locking_read (e))
      {
	tree blk;
	std::string name;
	if (unlocked_shared_map (fc, m, &blk, &name))
	  {
	    Value v = lower_expr (fc, e);
	    if (v.ok () && v.t && DECL_P (v.t))
	      {
		v.lvalue = true;
		v.is_mut = false;
	      }
	    return v;
	  }
      }
  switch (e->kind)
    {
    case E_IDENT:
      {
	LocalVar *lv = fc.lookup_var (e->name);
	if (lv)
	  {
	    if (lv->is_shared
		&& !shared_use_ok (fc, e->name, lv->type, e->loc,
				   !fc.lvalue_for_read))
	      return error_value ();
	    Value v = apply_smartcast (fc, e, local_value (fc, lv));
	    return v;
	  }
	Value v = lower_ident (fc, e, nullptr);
	return v;
      }
    case E_INDEX:
      return apply_smartcast (fc, e, shared_field_value
					 (fc, e, lower_index (fc, e, true),
					  true));
    case E_PREFIX:
      /* `*b? = v` of a reference B to an option: `(*b)? = v`, as with
	 the official compiler.  */
      if (e->op == T_STAR && e->a->kind == E_OR && e->a->or_kind != OR_BLOCK
	  && e->a->a)
	{
	  VType *rt0 = expr_type_quiet (fc, e->a->a);
	  VType *ru = rt0 ? unalias (rt0) : nullptr;
	  if (ru && ru->kind == TK_PTR
	      && unalias (ru->elem)->kind == TK_OPTION)
	    {
	      Expr *d = new_expr (E_PREFIX, e->loc);
	      d->op = T_STAR;
	      d->a = e->a->a;
	      Expr *o = new_expr (E_OR, e->a->loc);
	      *o = *e->a;
	      o->a = d;
	      return lower_lvalue (fc, o);
	    }
	}
      return lower_expr (fc, e);
    case E_OR:
      {
	/* `x?` of an option X that a variable or a field holds is its
	   value in place, as in `holder.values? << v`, after the check
	   that propagates none, and so is `x or { return }`, whose block
	   exits.  */
	std::string p;
	if ((e->or_kind != OR_BLOCK || block_exits (e->block))
	    && expr_path (e->a, p))
	  {
	    Value o = lower_lvalue (fc, e->a);
	    if (o.ok () && o.lvalue && unalias (o.type)->kind == TK_OPTION)
	      {
		Value chk = lower_expr (fc, e);
		if (!chk.ok ())
		  return chk;
		Value d (o.mut_opt
			 ? build_simple_mem_ref (mut_opt_payload
						   (fc, o.mut_opt, o.type))
			 : component (o.t, "data"), unalias (o.type)->elem);
		d.lvalue = true;
		d.is_mut = o.is_mut;
		return d;
	      }
	  }
	return lower_expr (fc, e);
      }
    case E_PAREN:
      fc.union_store = union_store;
      return lower_lvalue (fc, e->a);
    case E_COMPTIME_SELECTOR:
      fc.union_store = union_store;
      return lower_expr (fc, e);
    case E_IF:
      {
	/* An `if` that gives arrays or maps, which share what they hold,
	   gives one that is as mutable as the places that each branch
	   gives are, as with the official compiler: `(if c { a } else { b
	   })[0] = 1` changes A or B.  */
	Value r = lower_expr (fc, e);
	VType *ru = r.ok () ? unalias (r.type) : nullptr;
	if (!ru || (ru->kind != TK_ARRAY && ru->kind != TK_MAP)
	    || e->is_comptime || e->ifs.empty () || e->ifs.back ().cond)
	  return r;
	bool is_mut = true;
	bool saved = fc.discard;
	fc.discard = true;
	for (auto &b : e->ifs)
	  {
	    /* Branches that are their values alone.  */
	    Stmt *last = b.body && b.body->stmts.size () == 1
			 ? b.body->stmts.back () : nullptr;
	    if (b.is_guard || !last || last->kind != S_EXPR || !last->expr)
	      {
		is_mut = false;
		break;
	      }
	    fc.push_stmts ();
	    fc.push_scope ();
	    Value bv = lower_lvalue (fc, last->expr);
	    fc.pop_scope ();
	    fc.pop_stmts ();
	    if (!bv.ok () || !bv.lvalue || !bv.is_mut)
	      {
		is_mut = false;
		break;
	      }
	  }
	fc.discard = saved;
	r.is_mut = is_mut;
	return r;
      }
    case E_CALL:
      if (first_last_call (e))
	{
	  /* As with the official compiler, a.first () and a.last () are the
	     elements of A, as mutable as A is, or the array that a call
	     returns, which may share its elements.  */
	  Value r = lower_expr (fc, e);
	  if (!r.ok () || !r.lvalue)
	    return r;
	  Expr *ra = e->a->a;
	  bool is_mut = ra->kind == E_CALL && !first_last_call (ra);
	  if (!is_mut)
	    {
	      bool saved = fc.discard;
	      fc.discard = true;
	      fc.push_stmts ();
	      Value rv = lower_lvalue (fc, ra);
	      fc.pop_stmts ();
	      fc.discard = saved;
	      is_mut = rv.ok () && rv.is_mut;
	    }
	  r.is_mut = is_mut;
	  return r;
	}
      return lower_expr (fc, e);
    case E_SELECTOR:
      {
	if (e->a->kind == E_IDENT && !fc.lookup_var (e->a->name))
	  return lower_selector (fc, e, nullptr);
	/* typeof(x).idx and the like: a property of the type, as a value,
	   which a method may take, as `typeof[int]().idx.str()`.  */
	if (strip_parens (e->a)->kind == E_TYPEOF)
	  return lower_expr (fc, e);
	/* mod.Type.value  */
	if (e->a->kind == E_SELECTOR && e->a->a && e->a->a->kind == E_IDENT
	    && !fc.lookup_var (e->a->a->name))
	  {
	    VType *t = nullptr;
	    if (is_type_expr (fc, e->a, &t) && t)
	      return lower_selector (fc, e, nullptr);
	  }
	bool saved_fw = fc.field_write;
	fc.field_write = !fc.lvalue_for_read;
	Value obj;
	/* A shared field that a lock block locks, `lock x.f`, is reached
	   through the shared struct X that holds it, as with the official
	   compiler.  */
	LocalVar *slv = e->a->kind == E_IDENT ? fc.lookup_var (e->a->name)
			: nullptr;
	if (slv && slv->is_shared
	    && locked_shared (fc, e->a->name + "." + e->name))
	  obj = apply_smartcast (fc, e->a, local_value (fc, slv));
	else
	  obj = lower_lvalue (fc, e->a);
	fc.field_write = saved_fw;
	if (!obj.ok ())
	  return obj;
	if (e->a->kind == E_INDEX && unalias (obj.type)->kind == TK_PTR)
	  {
	    Value b = index_base (fc, e->a);
	    VType *bt0 = b.ok () ? unalias (b.type) : nullptr;
	    while (bt0 && bt0->kind == TK_PTR)
	      bt0 = unalias (bt0->elem);
	    if (bt0 && !pointer_map_read_ok (fc, bt0, e->a->loc))
	      return error_value ();
	  }
	/* The subject of a match branch of several variants.  */
	const std::vector<int> *vset = nullptr;
	{
	  std::string vp;
	  if (unalias (obj.type)->kind == TK_SUM && expr_path (e->a, vp))
	    vset = fc.find_variant_set (vp);
	}
	Value f = field_access (fc, obj, e->name, e->loc, false, vset);
	if (f.ok () && !check_visible_field (fc, obj.type, e->name, e->loc))
	  return error_value ();
	if (f.ok ())
	  report_field_deprecation (fc, obj.type, e->name, e->loc);
	if (union_store && f.through_union == 1
	    && unalias (f.type)->kind != TK_SHARED)
	  f.through_union = 0;
	else if (!union_read_ok (fc, f, e->loc, union_upstream (obj.type)))
	  return error_value ();
	f = shared_field_value (fc, e, f, !fc.lvalue_for_read);
	if (!f.ok ())
	  return f;
	return apply_smartcast (fc, e, f);
      }
    default:
      return lower_expr (fc, e);
    }
}

/* Whether the place LV, which LHS designates, may be modified by the
   assignment or the increment OP: if not, reports an error at LOC.  */

bool
writable_ok (FnCtx &fc, const Value &lv, Expr *lhs, location_t loc,
	     TokKind op)
{
  if (lv.is_mut)
    return true;
  std::string locked = read_locked_part (fc, lhs);
  if (!locked.empty ())
    {
      /* The official compiler misses the increments of the elements of a
	 locked array or map.  */
      Expr *x = strip_parens (lhs);
      bool missed = (op == T_INC || op == T_DEC) && x->kind == E_INDEX
		    && strip_parens (x->a)->kind == E_IDENT;
      return !stricter_rule (loc, missed ? Upstream::none : Upstream::error,
			     "%qs has an %<rlock%> but needs a %<lock%>",
			     locked.c_str ());
    }
  if (fc.unsafe_depth > 0 || fc.unsafe_fn)
    return true;
  std::string n = expr_to_string (lhs);
  if (lhs->kind == E_IDENT)
    error_at (loc, "%qs is immutable, declare it with %<mut%> to make it "
		   "mutable", n.c_str ());
  else if (lv.array_field)
    /* V's documentation has the fields of an array read-only, which the
       official V compiler checks only for a.len = n and a.len += n.  */
    return !stricter_rule (loc, lhs->kind == E_SELECTOR && lhs->name == "len"
			   && (op == T_ASSIGN || op == T_PLUS_ASSIGN)
			   ? Upstream::error : Upstream::none,
			   "%qs cannot be modified outside %<unsafe%>: the "
			   "fields of an array are read-only", n.c_str ());
  else if (lv.imm_field && lv.imm_owner->kind == TK_IFACE)
    error_at (loc, "field %qs of interface %qs is immutable",
	      lv.imm_field->name.c_str (), lv.imm_owner->name.c_str ());
  else if (lv.imm_field)
    error_at (loc, "field %qs of struct %qs is immutable",
	      lv.imm_field->name.c_str (),
	      (lv.imm_owner->decl ? lv.imm_owner->decl->name
	       : lv.imm_owner->name).c_str ());
  else
    error_at (loc, "cannot modify %qs: the value is immutable", n.c_str ());
  return false;
}

Value
lower_assign_value (FnCtx &fc, Expr *lhs, Value rhs, location_t loc)
{
  /* The official compiler lets a reflection loop assign integers to fields
     of enums, and the address of a reference to a @[heap] struct to a field
     that is one, which then is that reference.  */
  if (flag_v_issue_compatible && lhs->kind == E_COMPTIME_SELECTOR
      && lhs->b && rhs.ok ())
    {
      VType *lt = expr_type_quiet (fc, lhs);
      VType *lu = lt ? unalias (lt) : nullptr, *ru = unalias (rhs.type);
      if (lu && lu->kind == TK_ENUM
	  && (is_integer (rhs.type) || ru->kind == TK_INT_LIT))
	rhs = Value (fold_convert (gcc_type (lt), rhs.t), lt);
      else if (lu && lu->kind == TK_PTR && lu->elem && ru->kind == TK_PTR
	       && ru->elem && unalias (ru->elem) == lu
	       && unalias (lu->elem)->kind == TK_STRUCT
	       && unalias (lu->elem)->st && unalias (lu->elem)->st->is_heap)
	{
	  rhs = deref (rhs);
	  rhs.lvalue = false;
	}
    }
  /* Map element assignment: m[k] = v  */
  if (lhs->kind == E_INDEX && !(lhs->b && lhs->b->kind == E_RANGE))
    {
      Value base = lower_lvalue (fc, lhs->a);
      if (!base.ok ())
	return error_value ();
      while (unalias (base.type)->kind == TK_PTR
	     && (unalias (unalias (base.type)->elem)->kind == TK_MAP
		 || unalias (unalias (base.type)->elem)->kind == TK_ARRAY))
	base = deref_place (base);
      VType *bt_ = unalias (base.type);
      if (bt_->kind == TK_MAP)
	{
	  Value place = base;
	  place.is_mut = base.is_mut || !base.lvalue;
	  if (!writable_ok (fc, place, lhs, loc, T_ASSIGN))
	    return error_value ();
	  Value key = lower_expr (fc, lhs->b, bt_->elem);
	  key = map_key_value (fc, key, bt_->elem, lhs->b->loc);
	  Value val = convert_to (fc, rhs, bt_->elem2, loc, "assignment");
	  if (!key.ok () || !val.ok ())
	    return error_value ();
	  tree kp = map_key_ptr (fc, key, bt_->elem);
	  tree vtmp = save_to_tmp (fc, val.t);
	  v_mark_addressable (vtmp);
	  tree mp = addr_of (fc, base);
	  return Value (build_call_n (rt ("__v_map_set"), 6,
				      fold_convert (build_pointer_type
						    (ptr_type_node), mp),
				      kp,
				      build_fold_addr_expr (vtmp),
				      elem_size_tree (bt_->elem),
				      elem_size_tree (bt_->elem2),
				      build_int_cst (integer_type_node,
						     unalias (bt_->elem)->kind
						     == TK_STRING)),
			bt.void_);
	}
      if ((bt_->kind == TK_STRUCT || base.type->kind == TK_ALIAS)
	  && find_method (base.type, "[]=", nullptr))
	{
	  FnInfo *ov = find_method (base.type, "[]=", nullptr);
	  resolve_fn (ov);
	  Value idx;
	  if (!slice_index_arg (fc, ov, lhs, idx))
	    {
	      if (!lhs->args.empty ())
		{
		  error_at (lhs->args[0]->loc, "multi-index expressions on "
			    "overloaded %<[]%> require a %<[]SliceIndex%> "
			    "parameter");
		  return error_value ();
		}
	      idx = lower_expr (fc, lhs->b, ov->params.empty () ? nullptr
						     : ov->params[0]);
	    }
	  std::vector<Value> args;
	  args.push_back (idx);
	  args.push_back (rhs);
	  return call_method_value (fc, ov, base, args, loc);
	}
    }
  /* A reference given to a `mut` parameter of a struct makes the
     parameter refer to what it refers to, as with the official compiler,
     rather than changing the caller's struct.  */
  if (lhs->kind == E_IDENT)
    if (LocalVar *plv = fc.lookup_var (lhs->name))
      if (plv->is_param && plv->is_mut && plv->is_ref && !plv->captured
	  && plv->type && unalias (plv->type)->kind == TK_STRUCT
	  && unalias (rhs.type)->kind == TK_PTR
	  && unalias (unalias (rhs.type)->elem) == unalias (plv->type)
	  && TREE_CODE (TREE_TYPE (plv->decl)) == POINTER_TYPE)
	return Value (build2 (MODIFY_EXPR, TREE_TYPE (plv->decl), plv->decl,
			      fold_convert (TREE_TYPE (plv->decl), rhs.t)),
		      bt.void_);
  /* Assigning to what a smart cast narrows, as in `match x { A { x =
     x.next } }`, replaces the whole value, as with the official
     compiler.  */
  std::string cpath;
  std::string saved_uncast = fc.uncast_path;
  if (expr_path (lhs, cpath) && fc.find_cast (cpath))
    fc.uncast_path = cpath;
  fc.union_store = true;
  Value place = lower_lvalue (fc, lhs);
  fc.union_store = false;
  Value lv = auto_deref_target (fc, lhs, place, rhs.type);
  fc.uncast_path = saved_uncast;
  if (!lv.ok ())
    return error_value ();
  if (!lv.lvalue)
    {
      error_at (loc, "cannot assign to %qs", expr_to_string (lhs).c_str ());
      return error_value ();
    }
  if (!writable_ok (fc, lv, lhs, loc, T_ASSIGN))
    return error_value ();
  Value v = convert_to (fc, rhs, lv.type, loc, "assignment");
  if (!v.ok ())
    return error_value ();
  if (lv.mut_opt)
    {
      mut_opt_store (fc, lv.mut_opt, lv.type, v.t);
      return Value (build_empty_stmt (loc), bt.void_);
    }
  if (atomic_ref_p (lv.t))
    return Value (atomic_store (build_fold_addr_expr (lv.t),
				TREE_TYPE (lv.t), v.t), bt.void_);
  return Value (build2 (MODIFY_EXPR, TREE_TYPE (lv.t), lv.t, v.t),
		bt.void_);
}

/* ---------------------------------------------------------------------
   Operators.  */

static bool
is_flag_enum (VType *t)
{
  t = unalias (t);
  return t && t->kind == TK_ENUM && t->en && t->en->is_flag;
}

static Value
call_operator (FnCtx &fc, FnInfo *f, Value a, Value b, location_t loc)
{
  std::vector<Value> args;
  args.push_back (b);
  return call_method_value (fc, f, a, args, loc);
}

static FnInfo *
operator_method (VType *t, const char *op)
{
  VType *u = unalias (t);
  if (!u || !(u->kind == TK_STRUCT || t->kind == TK_ALIAS
	      || u->kind == TK_SUM))
    return nullptr;
  return find_method (t, op, nullptr);
}


/* The comparison CODE of the integers A and B, one signed and the other
   unsigned and at least as wide, by their values, as the official
   compiler compares them: a negative number is less than any unsigned
   one, and the others compare as unsigned numbers of the wider width.  */

static Value
mixed_sign_compare (FnCtx &fc, tree_code code, Value a, Value b)
{
  bool a_signed = unalias (a.type)->is_signed;
  unsigned prec = MAX (TYPE_PRECISION (TREE_TYPE (a.t)),
		       TYPE_PRECISION (TREE_TYPE (b.t)));
  tree ut = build_nonstandard_integer_type (prec, 1);
  tree x = save_to_tmp (fc, a.t), y = save_to_tmp (fc, b.t);
  tree s = a_signed ? x : y;
  tree neg = build2 (LT_EXPR, boolean_type_node, s,
		     build_zero_cst (TREE_TYPE (s)));
  tree cmp = build2 (code, boolean_type_node, fold_convert (ut, x),
		     fold_convert (ut, y));
  /* Whether a negative signed operand makes the comparison hold.  */
  bool neg_holds;
  switch (code)
    {
    case EQ_EXPR: neg_holds = false; break;
    case NE_EXPR: neg_holds = true; break;
    case LT_EXPR: case LE_EXPR: neg_holds = a_signed; break;
    default: neg_holds = !a_signed; break;
    }
  tree r = neg_holds
	   ? build2 (TRUTH_ORIF_EXPR, boolean_type_node, neg, cmp)
	   : build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
		     build1 (TRUTH_NOT_EXPR, boolean_type_node, neg), cmp);
  return Value (r, bt.bool_);
}

/* The comparison CODE of the integers A and B of any two types, by their
   values: neither is cut to the type of the other.  */

static Value
compare_integers (FnCtx &fc, tree_code code, Value a, Value b)
{
  tree ta = TREE_TYPE (a.t), tb = TREE_TYPE (b.t);
  if (TYPE_UNSIGNED (ta) != TYPE_UNSIGNED (tb))
    {
      tree s = TYPE_UNSIGNED (ta) ? tb : ta, u = TYPE_UNSIGNED (ta) ? ta : tb;
      if (TYPE_PRECISION (s) <= TYPE_PRECISION (u))
	return mixed_sign_compare (fc, code, a, b);
      ta = s;
    }
  else if (TYPE_PRECISION (tb) > TYPE_PRECISION (ta))
    ta = tb;
  return Value (fold_build2 (code, boolean_type_node, fold_convert (ta, a.t),
			     fold_convert (ta, b.t)), bt.bool_);
}

/* Whether T is the type of integers, not of literals, which compare by
   their values.  */

static bool
typed_integer_p (VType *t)
{
  return unalias (t)->kind == TK_INT;
}

/* The comparison of I with the bound END of a range, which is at or after
   it: the bound keeps its type, and so its value.  */

tree
range_ended (FnCtx &fc, Value i, Value end)
{
  return compare_integers (fc, GE_EXPR, i, end).t;
}

/* X as it is looked for among elements of type ET: an integer stays as it
   is, as it may be one that no element can be.  */

Value
searched_value (FnCtx &fc, Value x, VType *et, location_t loc)
{
  if (x.ok () && typed_integer_p (x.type) && typed_integer_p (et)
      && unalias (x.type)->is_char == unalias (et)->is_char)
    return x;
  if (refuse_int_as_float (fc, x, et, loc, nullptr))
    return error_value ();
  return convert_to (fc, x, et, loc);
}

/* The value V converted to the type ET of what it is stored in: an integer
   becomes a float only where the official compiler has it as CTX, or where
   there is no name for it.  */

Value
stored_value (FnCtx &fc, Value v, VType *et, location_t loc, const char *ctx)
{
  if (refuse_int_as_float (fc, v, et, loc, ctx))
    return error_value ();
  return convert_to (fc, v, et, loc);
}

/* The key K of a map with keys of type KT: a rune is none for a map of other
   integers, as with the official compiler.  */

Value
map_key_value (FnCtx &fc, Value k, VType *kt, location_t loc)
{
  if (k.ok () && unalias (k.type)->is_rune && typed_integer_p (kt)
      && !unalias (kt)->is_rune && fc.subst.empty () && !translated_code (fc))
    {
      error_at (loc, "cannot use %qs as %qs in map key; convert it explicitly",
		k.type->name.c_str (), kt->name.c_str ());
      return error_value ();
    }
  return stored_value (fc, k, kt, loc);
}

Value
build_eq (FnCtx &fc, Value a, Value b, location_t loc, bool ne)
{
  /* Shared values, as those of the fields that the value comparison of
     structs compares, compare what they hold, as with the official
     compiler.  */
  {
    VType *sa = unalias (a.type), *sb = unalias (b.type);
    if (sa->kind == TK_SHARED && sb->kind == TK_SHARED && sa->elem
	&& sb->elem)
      return build_eq (fc, Value (component (build_simple_mem_ref (a.t),
					     "val"), sa->elem),
		       Value (component (build_simple_mem_ref (b.t), "val"),
			      sb->elem), loc, ne);
  }
  VType *ta = unalias (a.type), *tb = unalias (b.type);
  auto res = [&] (tree t) {
    if (ne)
      t = fold_build1 (TRUTH_NOT_EXPR, boolean_type_node, t);
    return Value (t, bt.bool_);
  };
  /* none comparisons, also of a reference to an option, which compares
     the option, as with the official compiler.  */
  if (ta->kind == TK_PTR && unalias (ta->elem)->kind == TK_OPTION
      && tb->kind == TK_NONE)
    return build_eq (fc, deref (a), b, loc, ne);
  if (tb->kind == TK_PTR && unalias (tb->elem)->kind == TK_OPTION
      && ta->kind == TK_NONE)
    return build_eq (fc, a, deref (b), loc, ne);
  /* A result is none, as with the official compiler, when it fails.  */
  if ((ta->kind == TK_OPTION || ta->kind == TK_RESULT)
      && tb->kind == TK_NONE)
    {
      tree o = save_to_tmp (fc, a.t);
      return Value (build2 (ne ? EQ_EXPR : NE_EXPR, boolean_type_node,
			    opt_state (o),
			    build_int_cst (unsigned_char_type_node, 0)),
		    bt.bool_);
    }
  if ((tb->kind == TK_OPTION || tb->kind == TK_RESULT)
      && ta->kind == TK_NONE)
    return build_eq (fc, b, a, loc, ne);
  if (ta->kind == TK_NIL || tb->kind == TK_NIL)
    {
      Value x = ta->kind == TK_NIL ? b : a;
      /* As with the official compiler, only what can be nil.  */
      if (!x.mut_ref && fc.subst.empty () && !fc.discard && fc.file
	  && !translated_code (fc))
	switch (unalias (x.type)->kind)
	  {
	  case TK_IFACE: case TK_CHAN: case TK_MAP: case TK_THREAD:
	  case TK_INT: case TK_INT_LIT: case TK_FLOAT: case TK_FLOAT_LIT:
	  case TK_BOOL: case TK_STRING: case TK_ENUM: case TK_ARRAY:
	  case TK_FIXED: case TK_STRUCT: case TK_SUM:
	    error_at (loc, "cannot compare with %<nil%> because %qs is not a "
		      "pointer", x.type->name.c_str ());
	    return error_value ();
	  default:
	    break;
	  }
      /* An optional reference is nil when it is none, as with the
	 official compiler, or holds a null reference.  */
      VType *xu = unalias (x.type);
      if (xu->kind == TK_OPTION && unalias (xu->elem)->kind == TK_PTR)
	{
	  tree o = save_to_tmp (fc, x.t);
	  return res (build2 (TRUTH_ORIF_EXPR, boolean_type_node,
			      build2 (NE_EXPR, boolean_type_node,
				      opt_state (o),
				      build_zero_cst (TREE_TYPE
						      (opt_state (o)))),
			      build2 (EQ_EXPR, boolean_type_node,
				      fold_convert (ptr_type_node,
						    opt_data (o)),
				      null_pointer_node)));
	}
      if (unalias (x.type)->kind == TK_IFACE)
	{
	  tree o = save_to_tmp (fc, x.t);
	  return res (build2 (EQ_EXPR, boolean_type_node,
			      component (o, "_object"), null_pointer_node));
	}
      /* A mut parameter or receiver compares as the reference to the
	 caller's value that it is, as with the official V compiler.  */
      if (x.mut_ref && x.lvalue)
	return res (build2 (EQ_EXPR, boolean_type_node,
			    fold_convert (ptr_type_node, addr_of (fc, x)),
			    null_pointer_node));
      if (x.t && AGGREGATE_TYPE_P (TREE_TYPE (x.t)))
	{
	  error_at (loc, "cannot compare %qs with %<nil%>",
		    x.type->name.c_str ());
	  return error_value ();
	}
      return res (build2 (EQ_EXPR, boolean_type_node,
			  fold_convert (ptr_type_node, a.t),
			  fold_convert (ptr_type_node, b.t)));
    }
  /* User defined ==.  The official compiler has `!=` of instances of
     generic structs compare their fields all the same, and takes no
     operator of a generic alias.  */
  bool unused_op = flag_v_issue_compatible
		   && ((a.type->kind == TK_ALIAS && a.type->generic_of)
		       || (ne && ta->kind == TK_STRUCT && ta->generic_of));
  if (FnInfo *op = unused_op ? nullptr : operator_method (a.type, "=="))
    {
      Value r = call_operator (fc, op, a, b, loc);
      if (!r.ok ())
	return r;
      return res (r.t);
    }
  /* A reference to a number compared with a number compares the address
     with it, as with the official compiler, which takes a number other
     than 0, for nil, only in unsafe code.  */
  {
    bool ref_a = ta->kind == TK_PTR && ta->elem
		 && is_numeric (unalias (ta->elem)) && is_numeric (tb);
    bool ref_b = tb->kind == TK_PTR && tb->elem
		 && is_numeric (unalias (tb->elem)) && is_numeric (ta);
    /* But a C string literal compared with a byte compares its first
       byte, as with the official compiler.  */
    Value cp = ref_a ? a : b;
    Expr *cs = cp.src ? strip_parens (cp.src) : nullptr;
    if ((ref_a || ref_b) && cs && cs->kind == E_STRING && cs->str_kind == 'c')
      ref_a = ref_b = false;
    if (ref_a || ref_b)
      {
	Value p = ref_a ? a : b, n = ref_a ? b : a;
	tree nt = fold (n.t);
	bool zero = TREE_CODE (tree_strip_nop_conversions (nt)) == INTEGER_CST
		    && integer_zerop (tree_strip_nop_conversions (nt));
	if (!zero && fc.unsafe_depth == 0 && !c_interop_code (fc))
	  {
	    error_at (loc, "cannot use %qs as %qs outside %<unsafe%> code",
		      n.type->name.c_str (), p.type->name.c_str ());
	    return error_value ();
	  }
	if (!is_integer (unalias (n.type)))
	  {
	    error_at (loc, "cannot compare %qs with %qs",
		      p.type->name.c_str (), n.type->name.c_str ());
	    return error_value ();
	  }
	return res (build2 (EQ_EXPR, boolean_type_node,
			    fold_convert (pointer_sized_int_node, p.t),
			    fold_convert (pointer_sized_int_node, n.t)));
      }
  }
  if (is_numeric (ta) && is_numeric (tb))
    {
      if (typed_integer_p (ta) && typed_integer_p (tb))
	return compare_integers (fc, ne ? NE_EXPR : EQ_EXPR, a, b);
      VType *ct = common_type (a.type, b.type);
      if (!ct)
	{
	  error_at (loc, "cannot compare %qs and %qs", a.type->name.c_str (),
		    b.type->name.c_str ());
	  return error_value ();
	}
      if (ct->kind == TK_INT_LIT)
	ct = bt.int_;
      if (ct->kind == TK_FLOAT_LIT)
	ct = bt.f64;
      a = convert_to (fc, a, ct, loc);
      b = convert_to (fc, b, ct, loc);
      if (!a.ok () || !b.ok ())
	return error_value ();
      return Value (fold_build2 (ne ? NE_EXPR : EQ_EXPR, boolean_type_node,
				 a.t, b.t), bt.bool_);
    }
  /* A reference compared with a value of what it refers to compares
     that value, as with the official V compiler.  */
  if (ta->kind == TK_PTR && tb->kind != TK_PTR && ta->elem
      && unalias (ta->elem) == tb)
    return build_eq (fc, deref (a), b, loc, ne);
  if (tb->kind == TK_PTR && ta->kind != TK_PTR && tb->elem
      && unalias (tb->elem) == ta)
    return build_eq (fc, a, deref (b), loc, ne);
  if (ta->kind == TK_IFACE && tb->kind != TK_IFACE)
    b = convert_to (fc, b, a.type, loc);
  else if (ta->kind == TK_SUM && tb->kind != TK_SUM)
    b = convert_to (fc, b, a.type, loc);
  else if (tb->kind == TK_SUM && ta->kind != TK_SUM)
    a = convert_to (fc, a, b.type, loc);
  else if (tb->kind == TK_OPTION && ta->kind != TK_OPTION)
    return build_eq (fc, b, a, loc, ne);
  else if (ta->kind == TK_OPTION && tb->kind != TK_OPTION)
    {
      /* opt == value: present and equal.  */
      tree o = save_to_tmp (fc, a.t);
      Value d (opt_data (o), ta->elem);
      Value eq = build_eq (fc, d, b, loc, false);
      if (!eq.ok ())
	return eq;
      return res (build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
			  build2 (EQ_EXPR, boolean_type_node, opt_state (o),
				  build_int_cst (unsigned_char_type_node, 0)),
			  eq.t));
    }
  else if (ta->kind == TK_ARRAY && b.type->kind != TK_ARRAY
	   && unalias (b.type)->kind == TK_ARRAY)
    ;
  else if (ta->kind == TK_ENUM && tb->kind == TK_INT_LIT)
    b = convert_to (fc, b, bt.int_, loc);
  if (!a.ok () || !b.ok ())
    return error_value ();
  ta = unalias (a.type);
  tb = unalias (b.type);
  switch (ta->kind)
    {
    case TK_PTR:
    case TK_BOOL: case TK_ENUM: case TK_VOIDPTR: case TK_FN:
    case TK_CHAN: case TK_THREAD:
      if (AGGREGATE_TYPE_P (TREE_TYPE (b.t))
	  || SCALAR_FLOAT_TYPE_P (TREE_TYPE (b.t)))
	break;
      return Value (fold_build2 (ne ? NE_EXPR : EQ_EXPR, boolean_type_node,
				 a.t, fold_convert (TREE_TYPE (a.t), b.t)),
		    bt.bool_);
    case TK_STRING:
      if (tb->kind != TK_STRING)
	break;
      return res (build_call_n (rt ("__v_string_eq"), 2, a.t, b.t));
    case TK_IFACE:
      {
	if (tb->kind != TK_IFACE)
	  break;
	tree ea = eq_fn_decl (a.type);
	return res (build_call_n (ea, 2, a.t, b.t));
      }
    case TK_ARRAY: case TK_FIXED: case TK_STRUCT: case TK_SUM: case TK_MAP:
    case TK_OPTION: case TK_RESULT: case TK_TUPLE:
      {
	if (ta != tb && !(ta->kind == TK_ARRAY && tb->kind == TK_ARRAY
			  && unalias (ta->elem) == unalias (tb->elem)))
	  break;
	tree fn = eq_fn_decl (a.type);
	return res (build_call_n (fn, 2, a.t, fold_build1 (VIEW_CONVERT_EXPR,
							    TREE_TYPE (a.t),
							    b.t)));
      }
    default:
      break;
    }
  error_at (loc, "cannot compare %qs with %qs", a.type->name.c_str (),
	    b.type->name.c_str ());
  return error_value ();
}

/* Whether A and B, of different types, may be compared with == and !=, as with
   the official compiler: numbers with others, references and functions with
   what they may be at run time, an interface with what it may hold.  */

static bool compatible_pointees (VType *a, VType *b);

static bool
comparable_p (FnCtx &fc, const Value &a, const Value &b)
{
  VType *ta = unalias (a.type), *tb = unalias (b.type);
  if (translated_code (fc))
    return true;
  /* A char with a literal of a rune, which takes its type.  */
  if (ta == tb && ta->is_char && fc.subst.empty ())
    for (const Value *v : { &a, &b })
      if (Expr *x = strip_parens (v->src))
	if (x->kind == E_CHAR)
	  return false;
  if (ta == tb)
    return true;
  auto either = [&] (TypeKind k) { return ta->kind == k || tb->kind == k; };
  if (either (TK_NONE) || either (TK_NIL) || either (TK_IFACE)
      || either (TK_SHARED) || either (TK_GENERIC))
    return true;
  /* A reference, and a value of what it refers to.  */
  if ((ta->kind == TK_PTR && ta->elem && unalias (ta->elem) == tb)
      || (tb->kind == TK_PTR && tb->elem && unalias (tb->elem) == ta))
    return true;
  if (either (TK_ENUM) && (is_integer (ta) || is_integer (tb)))
    for (const Value *v : { &a, &b })
      if (Expr *x = strip_parens (v->src))
	if (x->kind == E_SELECTOR && x->name == "value" && x->a
	    && x->a->kind == E_IDENT && fc.ct.count (x->a->name))
	  return true;
  if (either (TK_OPTION))
    for (const Value *v : { &a, &b })
      {
	std::string path;
	if (v->src && expr_path (strip_parens (v->src), path))
	  if (const SmartCast *sc = fc.find_cast (path))
	    if (sc->from && unalias (sc->from)->kind == TK_OPTION)
	      return true;
      }
  if (either (TK_ENUM) || either (TK_SUM) || either (TK_OPTION)
      || either (TK_RESULT) || either (TK_BOOL) || either (TK_MAP))
    return ta->kind == tb->kind && (ta->kind == TK_OPTION
				    || ta->kind == TK_MAP);
  if (ta->kind == TK_FN && tb->kind == TK_FN)
    {
      bool unused = false;
      return fn_types_compatible (ta, tb, &unused)
	     || fn_types_compatible (tb, ta, &unused);
    }
  if (either (TK_CHAN))
    return either (TK_VOIDPTR) && !fc.subst.empty ();
  if (is_numeric (ta) && is_numeric (tb))
    {
      /* A char is equal to bytes and literals alone, and a rune or a uint
	 to no float.  */
      if (ta->is_char || tb->is_char)
	{
	  VType *o = ta->is_char ? tb : ta;
	  const Value &ov = ta->is_char ? b : a;
	  return o == bt.u8 || o->kind == TK_INT_LIT
		 || (o->is_rune && !fc.subst.empty ()
		     && TREE_CODE (ov.t) == INTEGER_CST);
	}
      if (((ta->is_rune || ta == bt.uint) && is_float (tb))
	  || ((tb->is_rune || tb == bt.uint) && is_float (ta)))
	return false;
      /* Nor is a signed integer to an unsigned one that is wider, unless
	 its value is known.  */
      if (!fc.subst.empty () || ta->kind != TK_INT || tb->kind != TK_INT
	  || ta->is_rune || tb->is_rune || ta->is_signed == tb->is_signed)
	return true;
      const Value &s = ta->is_signed ? a : b, &u = ta->is_signed ? b : a;
      Expr *ux = strip_parens (u.src);
      return unalias (s.type)->bits >= unalias (u.type)->bits
	     || TREE_CODE (s.t) == INTEGER_CST
	     || TREE_CODE (u.t) == INTEGER_CST
	     || (ux && (ux->kind == E_SIZEOF || ux->kind == E_OFFSETOF));
    }
  bool pa = is_ptr_like (ta), pb = is_ptr_like (tb);
  if (pa && pb)
    return either (TK_VOIDPTR)
	   || (ta->kind == TK_PTR && tb->kind == TK_PTR
	       && compatible_pointees (ta->elem, tb->elem));
  if (!pa && !pb)
    return true;
  VType *p = pa ? ta : tb, *o = pa ? tb : ta;
  const Value &n = pa ? b : a;
  if (!is_numeric (o))
    return false;
  if (p->kind == TK_PTR && p->elem && is_numeric (unalias (p->elem)))
    return true;
  tree nt = tree_strip_nop_conversions (fold (n.t));
  bool zero = TREE_CODE (nt) == INTEGER_CST && integer_zerop (nt);
  return p->kind != TK_FN && (zero || (p->kind == TK_VOIDPTR
				       && !fc.subst.empty ()));
}

Value
build_compare (FnCtx &fc, TokKind op, Value a, Value b, location_t loc)
{
  if ((op == T_EQ || op == T_NE) && a.ok () && b.ok ()
      && !comparable_p (fc, a, b))
    {
      error_at (loc, "cannot compare %qs with %qs", a.type->name.c_str (),
		b.type->name.c_str ());
      return error_value ();
    }
  if (op == T_EQ || op == T_NE)
    {
      /* The official compiler takes no operator of the left operand where
	 the right one is of an alias of a reference.  */
      if (flag_v_issue_compatible && a.ok () && b.ok ()
	  && a.type->kind == TK_ALIAS && b.type->kind == TK_ALIAS
	  && unalias (a.type)->kind != TK_PTR
	  && unalias (b.type)->kind == TK_PTR)
	a.type = unalias (a.type);
      /* As with the official V compiler, == and != on references to
	 structs, sums and interfaces compare what they refer to, but for
	 immutable reference parameters and receivers of structs, which
	 compare by address, as V's documentation says, and addresses taken
	 with `&`, unless the type defines ==; index(), `in` and the
	 equality of arrays compare references by address.  */
      VType *ta = unalias (a.type), *tb = unalias (b.type);
      /* An address taken with `&` of a place compares as an address.  */
      auto taken = [] (const Value &v) {
	Expr *x = strip_parens (v.src);
	if (!x || x->kind != E_PREFIX || x->op != T_AMP || !x->a)
	  return false;
	Expr *p = strip_parens (x->a);
	return p->kind == E_IDENT || p->kind == E_SELECTOR
	       || p->kind == E_INDEX
	       || (p->kind == E_PREFIX && p->op == T_STAR);
      };
      /* As with the official compiler, references to options of such
	 references compare what those refer to when both hold one.  */
      if (ta->kind == TK_OPTION && tb->kind == TK_OPTION && ta == tb
	  && ta->elem && unalias (ta->elem)->kind == TK_PTR
	  && unalias (ta->elem)->elem
	  && (unalias (unalias (ta->elem)->elem)->kind == TK_STRUCT
	      || unalias (unalias (ta->elem)->elem)->kind == TK_SUM
	      || unalias (unalias (ta->elem)->elem)->kind == TK_IFACE))
	{
	  tree oa = save_to_tmp (fc, a.t), ob = save_to_tmp (fc, b.t);
	  tree pa = build2 (EQ_EXPR, boolean_type_node, opt_state (oa),
			    build_int_cst (TREE_TYPE (opt_state (oa)), 0));
	  tree pb = build2 (EQ_EXPR, boolean_type_node, opt_state (ob),
			    build_int_cst (TREE_TYPE (opt_state (ob)), 0));
	  tree bty = gcc_type (bt.bool_);
	  tree r = fc.tmp (bty);
	  fc.push_stmts ();
	  Value veq = build_compare (fc, T_EQ, Value (opt_data (oa), ta->elem),
				     Value (opt_data (ob), tb->elem), loc);
	  if (veq.ok ())
	    fc.add (build2 (MODIFY_EXPR, bty, r, fold_convert (bty, veq.t)));
	  tree vals = fc.pop_stmts ();
	  if (!veq.ok ())
	    return veq;
	  tree states = build2 (MODIFY_EXPR, bty, r,
				fold_convert (bty, build2 (EQ_EXPR,
							   boolean_type_node,
							   pa, pb)));
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (TRUTH_ANDIF_EXPR, boolean_type_node, pa, pb),
			  vals, states));
	  tree t = op == T_NE ? fold_build1 (TRUTH_NOT_EXPR, bty, r) : r;
	  return Value (t, bt.bool_);
	}
      /* References to sums and interfaces compare as those to structs,
	 as with the official compiler.  */
      VType *pe = ta->kind == TK_PTR && ta->elem ? unalias (ta->elem)
		  : nullptr;
      if (ta->kind == TK_PTR && tb->kind == TK_PTR && ta->elem && tb->elem
	  && (pe->kind == TK_STRUCT || pe->kind == TK_SUM
	      || pe->kind == TK_IFACE)
	  && unalias (ta->elem) == unalias (tb->elem)
	  /* A == of the type is used even then, as V's documentation
	     has it.  */
	  && (((!(a.ref_param || b.ref_param) || pe->kind != TK_STRUCT)
	       && !taken (a) && !taken (b))
	      || operator_method (ta->elem, "=="))
	  && !integer_zerop (tree_strip_nop_conversions (a.t))
	  && !integer_zerop (tree_strip_nop_conversions (b.t)))
	{
	  /* Nil safely, as with the official compiler: what references
	     refer to is compared only when neither is nil.  */
	  Value da = a, db = b;
	  da.t = save_to_tmp (fc, a.t);
	  db.t = save_to_tmp (fc, b.t);
	  tree bty = gcc_type (bt.bool_);
	  tree r = fc.tmp (bty);
	  fc.push_stmts ();
	  Value veq = build_eq (fc, deref (da), deref (db), loc, op == T_NE);
	  if (veq.ok ())
	    fc.add (build2 (MODIFY_EXPR, bty, r, fold_convert (bty, veq.t)));
	  tree vals = fc.pop_stmts ();
	  if (!veq.ok ())
	    return veq;
	  tree ptrs = build2 (MODIFY_EXPR, bty, r,
			      fold_convert (bty,
					    build2 (op == T_NE ? NE_EXPR
						    : EQ_EXPR,
						    boolean_type_node, da.t,
						    db.t)));
	  tree both = build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
			      build2 (NE_EXPR, boolean_type_node, da.t,
				      build_int_cst (TREE_TYPE (da.t), 0)),
			      build2 (NE_EXPR, boolean_type_node, db.t,
				      build_int_cst (TREE_TYPE (db.t), 0)));
	  fc.add (build3 (COND_EXPR, void_type_node, both, vals, ptrs));
	  return Value (r, bt.bool_);
	}
      return build_eq (fc, a, b, loc, op == T_NE);
    }
  VType *ta = unalias (a.type), *tb = unalias (b.type);
  /* User defined <.  */
  if (FnInfo *lt = operator_method (a.type, "<"))
    {
      Value x = a, y = b;
      bool negate = false;
      switch (op)
	{
	case T_LT: break;
	case T_GT: std::swap (x, y); break;
	case T_LE: std::swap (x, y); negate = true; break;
	case T_GE: negate = true; break;
	default: break;
	}
      Value r = call_operator (fc, lt, x, y, loc);
      if (!r.ok ())
	return r;
      if (negate)
	r.t = fold_build1 (TRUTH_NOT_EXPR, boolean_type_node, r.t);
      return Value (r.t, bt.bool_);
    }
  tree_code code = op == T_LT ? LT_EXPR : op == T_LE ? LE_EXPR
		   : op == T_GT ? GT_EXPR : GE_EXPR;
  /* As with the official compiler, a char is ordered as the number that it
     is.  */
  for (Value *v : { &a, &b })
    if (unalias (v->type)->is_char && is_numeric (ta) && is_numeric (tb))
      *v = Value (fold_convert (gcc_type (bt.int_), v->t), bt.int_);
  ta = unalias (a.type);
  tb = unalias (b.type);
  if (ta->kind == TK_STRING && tb->kind == TK_STRING)
    {
      tree c = build_call_n (rt ("__v_string_cmp"), 2, a.t, b.t);
      return Value (fold_build2 (code, boolean_type_node, c,
				 integer_zero_node), bt.bool_);
    }
  if (is_numeric (ta) && is_numeric (tb))
    {
      if (typed_integer_p (ta) && typed_integer_p (tb))
	return compare_integers (fc, code, a, b);
      VType *ct = common_type (a.type, b.type);
      if (!ct)
	{
	  error_at (loc, "cannot compare %qs and %qs", a.type->name.c_str (),
		    b.type->name.c_str ());
	  return error_value ();
	}
      if (ct->kind == TK_INT_LIT)
	ct = bt.int_;
      if (ct->kind == TK_FLOAT_LIT)
	ct = bt.f64;
      a = convert_to (fc, a, ct, loc);
      b = convert_to (fc, b, ct, loc);
      if (!a.ok () || !b.ok ())
	return error_value ();
      return Value (fold_build2 (code, boolean_type_node, a.t, b.t),
		    bt.bool_);
    }
  if ((ta->kind == TK_ENUM && (tb->kind == TK_ENUM || tb->kind == TK_INT_LIT))
      || (is_pointer (ta) && is_pointer (tb)))
    return Value (fold_build2 (code, boolean_type_node, a.t,
			       fold_convert (TREE_TYPE (a.t), b.t)),
		  bt.bool_);
  error_at (loc, "cannot compare %qs with %qs using %qs",
	    a.type->name.c_str (), b.type->name.c_str (), tok_kind_name (op));
  return error_value ();
}

static Value
int_div (FnCtx &fc, TokKind op, tree a, tree b, VType *t, location_t loc)
{
  tree gt = gcc_type (t);
  tree bb = save_to_tmp (fc, b);
  tree aa = save_to_tmp (fc, a);
  /* Division by zero panics.  */
  if (!(TREE_CODE (bb) == INTEGER_CST && !integer_zerop (bb)))
    {
      tree call = build_call_n (rt (op == T_PERCENT ? "__v_panic_mod0"
				    : "__v_panic_div0"), 0);
      SET_EXPR_LOCATION (call, loc);
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (EQ_EXPR, boolean_type_node, bb,
			      build_int_cst (gt, 0)),
		      call, build_empty_stmt (loc)));
    }
  tree_code code = op == T_SLASH ? TRUNC_DIV_EXPR : TRUNC_MOD_EXPR;
  if (unalias (t)->is_signed
      && !(TREE_CODE (bb) == INTEGER_CST && !integer_all_onesp (bb)))
    {
      /* min / -1 is min, min % -1 is 0 (no trap).  */
      tree m1 = build_int_cst (gt, -1);
      tree alt = op == T_SLASH
		 ? fold_build1 (NEGATE_EXPR, gt, aa) : build_int_cst (gt, 0);
      return Value (build3 (COND_EXPR, gt,
			    build2 (EQ_EXPR, boolean_type_node, bb, m1), alt,
			    build2 (code, gt, aa, bb)), t);
    }
  return Value (fold_build2 (code, gt, aa, bb), t);
}

static Value
build_shift (FnCtx &fc, TokKind op, Value a, Value b, location_t loc)
{
  VType *t = unalias (a.type);
  if (t->kind == TK_INT_LIT)
    {
      a = default_literal (a);
      t = unalias (a.type);
    }
  if (!is_integer (t) || !is_integer (b.type))
    {
      error_at (loc, "shift operands must be integers");
      return error_value ();
    }
  tree gt = gcc_type (a.type);
  unsigned bits = TYPE_PRECISION (gt);
  /* V reads the count at its own width, as an unsigned number: a negative
     count, or one of at least the width of the shifted value, gives 0,
     for >> of a negative value too (V's C backend does the same).  */
  bool lit_count = unalias (b.type)->kind == TK_INT_LIT && b.src
		   && strip_parens (b.src)->kind == E_INT;
  b = default_literal (b);
  tree uct = unsigned_type_for (TREE_TYPE (b.t));
  tree cnt_u = fold_convert (uct, b.t);
  /* As V's documentation has it, >> of a negative i128 by all of its
     bits or more gives -1.  */
  bool sign_fill = op == T_SHR && t->is_signed && bits == 128;
  /* As with the official compiler, a literal count of the width of the
     shifted integer or more is refused.  */
  if (lit_count && TREE_CODE (b.t) == INTEGER_CST && tree_int_cst_sgn (b.t) >= 0
      && fc.subst.empty () && !fc.discard
      && (!tree_fits_uhwi_p (b.t) || tree_to_uhwi (b.t) >= bits))
    {
      error_at (loc, "shift count for type %qs too large (maximum: %u bits)",
		a.type->name.c_str (), bits - 1);
      return error_value ();
    }
  if (TREE_CODE (cnt_u) == INTEGER_CST)
    {
      if (!tree_fits_uhwi_p (cnt_u) || tree_to_uhwi (cnt_u) >= bits)
	{
	  if (sign_fill)
	    {
	      tree x = save_to_tmp (fc, a.t);
	      return Value (build3 (COND_EXPR, gt,
				    build2 (LT_EXPR, boolean_type_node, x,
					    build_int_cst (gt, 0)),
				    build_int_cst (gt, -1),
				    build_int_cst (gt, 0)), a.type);
	    }
	  return Value (build_int_cst (gt, 0), a.type);
	}
      tree cnt = fold_convert (unsigned_type_node, cnt_u);
      tree_code code = op == T_SHL ? LSHIFT_EXPR : RSHIFT_EXPR;
      tree x = a.t;
      if (op == T_USHR)
	{
	  tree ut = unsigned_type_for (gt);
	  return Value (fold_convert (gt, fold_build2 (RSHIFT_EXPR, ut,
						       fold_convert (ut, x),
						       cnt)), a.type);
	}
      return Value (fold_build2 (code, gt, x, cnt), a.type);
    }
  tree c = save_to_tmp (fc, cnt_u);
  tree x = save_to_tmp (fc, a.t);
  tree big = build2 (GE_EXPR, boolean_type_node, c, build_int_cst (uct, bits));
  tree c32 = fold_convert (unsigned_type_node, c);
  tree normal;
  tree over = build_int_cst (gt, 0);
  if (sign_fill)
    over = build3 (COND_EXPR, gt,
		   build2 (LT_EXPR, boolean_type_node, x,
			   build_int_cst (gt, 0)),
		   build_int_cst (gt, -1), build_int_cst (gt, 0));
  if (op == T_SHL)
    normal = build2 (LSHIFT_EXPR, gt, x, c32);
  else if (op == T_USHR || !t->is_signed)
    {
      tree ut = unsigned_type_for (gt);
      normal = fold_convert (gt, build2 (RSHIFT_EXPR, ut,
					 fold_convert (ut, x), c32));
    }
  else
    normal = build2 (RSHIFT_EXPR, gt, x, c32);
  return Value (build3 (COND_EXPR, gt, big, over, normal), a.type);
}

/* The binary operation OP of A and B in a translated file, as C has it,
   into OUT, if C has its own rules for it: of scalars of other types, or
   of bools, enums or integers narrower than an int, by C's usual
   arithmetic conversions; shifts of integers at the width of the type
   that C promotes them to; `&&` and `||` of scalars and references; and
   functions compared with integers.  Otherwise A and B may be made what
   V's rules take: the integer scalar that offsets a reference an i64, and
   a reference that a scalar is added to the left operand.  */

static bool
c_binop (FnCtx &fc, TokKind op, Value &a, Value &b, location_t loc,
	 Value &out)
{
  VType *ta = unalias (a.type), *tb = unalias (b.type);
  auto ref = [] (VType *t) {
    return t->kind == TK_PTR || t->kind == TK_VOIDPTR || t->kind == TK_FN
	   || t->kind == TK_NIL;
  };
  if (op == T_AND || op == T_OR)
    {
      if ((ta->kind == TK_BOOL && tb->kind == TK_BOOL)
	  || !(c_scalar (ta) || ref (ta)) || !(c_scalar (tb) || ref (tb)))
	return false;
      Value x = c_truth (fc, a), y = c_truth (fc, b);
      out = Value (fold_build2 (op == T_AND ? TRUTH_ANDIF_EXPR
				: TRUTH_ORIF_EXPR, boolean_type_node,
				fold_convert (boolean_type_node, x.t),
				fold_convert (boolean_type_node, y.t)),
		   bt.bool_);
      return true;
    }
  auto integral = [] (VType *t) {
    return c_scalar (t) && !c_floating (t);
  };
  /* A reference offset by an integer scalar.  */
  if ((op == T_PLUS || op == T_MINUS)
      && (ta->kind == TK_PTR || ta->kind == TK_VOIDPTR) && integral (tb))
    {
      b = Value (fold_convert (gcc_type (bt.i64), b.t), bt.i64);
      return false;
    }
  if (op == T_PLUS && (tb->kind == TK_PTR || tb->kind == TK_VOIDPTR)
      && integral (ta))
    {
      Value x = a;
      a = b;
      b = Value (fold_convert (gcc_type (bt.i64), x.t), bt.i64);
      return false;
    }
  /* A function compared with an integer, as its address.  */
  if ((op == T_EQ || op == T_NE)
      && ((ta->kind == TK_FN && integral (tb))
	  || (tb->kind == TK_FN && integral (ta))))
    {
      tree it = gcc_type (bt.i64);
      out = Value (fold_build2 (op == T_EQ ? EQ_EXPR : NE_EXPR,
				boolean_type_node, fold_convert (it, a.t),
				fold_convert (it, b.t)), bt.bool_);
      return true;
    }
  if (!c_scalar (ta) || !c_scalar (tb))
    return false;
  if (op == T_SHL || op == T_SHR || op == T_USHR)
    {
      if (!integral (ta) || !integral (tb))
	return false;
      VType *lt = c_promote (ta);
      if (op == T_USHR)
	lt = c_unsigned_of (lt);
      int w = c_bits (lt);
      /* As with the official compiler, a literal count of the width of
	 a shifted integer that is no literal or more is refused.  */
      if (ta->kind != TK_INT_LIT && tb->kind == TK_INT_LIT
	  && TREE_CODE (b.t) == INTEGER_CST && tree_int_cst_sgn (b.t) >= 0
	  && fc.subst.empty () && !fc.discard
	  && (!tree_fits_uhwi_p (b.t) || tree_to_uhwi (b.t) >= (unsigned) w))
	{
	  error_at (loc, "shift count for type %qs too large (maximum: %d "
		    "bits)", a.type->name.c_str (), w - 1);
	  out = error_value ();
	  return true;
	}
      tree wt = gcc_type (lt);
      if (lt == bt.int_)
	wt = gcc_type (bt.i32);
      tree x = save_to_tmp (fc, fold_convert (wt, a.t));
      tree it = gcc_type (bt.i64);
      tree n = save_to_tmp (fc, fold_convert (it, b.t));
      /* Counts that are negative or not less than the width give 0.  */
      tree out_of_range
	= fold_build2 (TRUTH_ORIF_EXPR, boolean_type_node,
		       fold_build2 (LT_EXPR, boolean_type_node, n,
				    build_int_cst (it, 0)),
		       fold_build2 (GE_EXPR, boolean_type_node, n,
				    build_int_cst (it, w)));
      tree sh = fold_build2 (op == T_SHL ? LSHIFT_EXPR : RSHIFT_EXPR, wt, x,
			     fold_convert (unsigned_type_node, n));
      tree r = fold_build3 (COND_EXPR, wt, out_of_range,
			    build_int_cst (wt, 0), sh);
      out = Value (fold_convert (gcc_type (lt), r), lt);
      return true;
    }
  /* Literals of both sides and numbers of a type of their own of 32 bits
   or more, but V's int, which C's operations keep at its width, keep V's
   rules, as do floats.  */
  if (ta->kind == TK_INT_LIT && tb->kind == TK_INT_LIT)
    return false;
  if (c_floating (ta) && c_floating (tb))
    return false;
  bool plain = ta == tb && ta->kind == TK_INT && c_bits (ta) >= 32
	       && ta != bt.int_;
  if (plain || (ta == tb && ta->kind == TK_FLOAT))
    return false;
  VType *ct = c_common (ta, tb);
  tree gt = gcc_type (ct);
  tree x = fold_convert (gt, a.t), y = fold_convert (gt, b.t);
  tree_code code = ERROR_MARK;
  switch (op)
    {
    case T_EQ: code = EQ_EXPR; break;
    case T_NE: code = NE_EXPR; break;
    case T_LT: code = LT_EXPR; break;
    case T_LE: code = LE_EXPR; break;
    case T_GT: code = GT_EXPR; break;
    case T_GE: code = GE_EXPR; break;
    default: break;
    }
  if (code != ERROR_MARK)
    {
      out = Value (fold_build2 (code, boolean_type_node, x, y), bt.bool_);
      return true;
    }
  switch (op)
    {
    case T_PLUS: code = PLUS_EXPR; break;
    case T_MINUS: code = MINUS_EXPR; break;
    case T_STAR: code = MULT_EXPR; break;
    case T_AMP: code = BIT_AND_EXPR; break;
    case T_PIPE: code = BIT_IOR_EXPR; break;
    case T_CARET: code = BIT_XOR_EXPR; break;
    default: break;
    }
  if ((op == T_SLASH || op == T_PERCENT) && !c_floating (ct))
    {
      out = c_narrow_int (int_div (fc, op, x, y, ct, loc));
      return true;
    }
  if (op == T_SLASH)
    code = RDIV_EXPR;
  if (code == ERROR_MARK
      || (c_floating (ct)
	  && (code == BIT_AND_EXPR || code == BIT_IOR_EXPR
	      || code == BIT_XOR_EXPR)))
    return false;
  out = c_narrow_int (Value (fold_build2 (code, gt, x, y), ct));
  return true;
}

Value
build_binop (FnCtx &fc, TokKind op, Value a, Value b, location_t loc)
{
  if (!a.ok () || !b.ok ())
    return error_value ();
  if (translated_code (fc))
    {
      Value r;
      if (c_binop (fc, op, a, b, loc, r))
	return r;
    }
  switch (op)
    {
    case T_EQ: case T_NE: case T_LT: case T_LE: case T_GT: case T_GE:
      return build_compare (fc, op, a, b, loc);
    case T_AND:
    case T_OR:
      {
	a = convert_to (fc, a, bt.bool_, loc);
	b = convert_to (fc, b, bt.bool_, loc);
	if (!a.ok () || !b.ok ())
	  return error_value ();
	return Value (fold_build2 (op == T_AND ? TRUTH_ANDIF_EXPR
				   : TRUTH_ORIF_EXPR, boolean_type_node,
				   a.t, b.t), bt.bool_);
      }
    default:
      break;
    }
  VType *ta = unalias (a.type), *tb = unalias (b.type);
  /* Operator overloading.  */
  {
    const char *opname = tok_kind_name (op);
    if (FnInfo *ov = operator_method (a.type, opname))
      return call_operator (fc, ov, a, b, loc);
    /* Of references to a type whose operator takes references, as
       `fn (a &Sum) + (b &Sum) &Sum`, as with the official compiler, for
       which `-` of references stays their difference.  */
    if (op != T_MINUS && ta->kind == TK_PTR && tb->kind == TK_PTR
	&& ta->elem && tb->elem
	&& unalias (ta->elem) == unalias (tb->elem))
      if (FnInfo *ov = operator_method (ta->elem, opname))
	if (ov->recv_ptr)
	  return call_operator (fc, ov, a, b, loc);
  }
  if (op == T_SHL || op == T_SHR || op == T_USHR)
    {
      /* A shift of literals is a literal, as their other operations are:
	 `x |= 1 << 13` takes the type of x.  */
      if (ta->kind == TK_INT_LIT && tb->kind == TK_INT_LIT && op != T_USHR
	  && TREE_CODE (a.t) == INTEGER_CST && TREE_CODE (b.t) == INTEGER_CST
	  && tree_fits_uhwi_p (b.t) && tree_to_uhwi (b.t) < 64)
	{
	  widest_int w = wi::to_widest (a.t);
	  unsigned n = tree_to_uhwi (b.t);
	  w = op == T_SHL ? wi::lshift (w, n) : wi::arshift (w, n);
	  if (wi::fits_shwi_p (w))
	    return Value (wide_int_to_tree (gcc_type (bt.i64), w), bt.int_lit);
	  if (wi::ltu_p (w, wi::lshift (widest_int (1), 64)))
	    return Value (wide_int_to_tree (gcc_type (bt.u64), w), bt.int_lit);
	}
      /* As with the official compiler, `>>>` reads a literal as an i32.  */
      if (op == T_USHR && ta->kind == TK_INT_LIT)
	{
	  a = Value (fold_convert (gcc_type (bt.i32), a.t), bt.i32);
	  ta = unalias (a.type);
	}
      Value r = build_shift (fc, op, a, b, loc);
      /* As with the official compiler, `>>>` reads the bits of a signed
	 integer as those of the unsigned one of its width, which is its
	 type.  */
      if (op == T_USHR && r.ok () && ta->kind == TK_INT && ta->is_signed
	  && !ta->is_char)
	{
	  VType *ut = ta->bits == 8 ? bt.u8 : ta->bits == 16 ? bt.u16
		      : ta->bits == 32 ? bt.u32 : ta->bits == 64 ? bt.u64
		      : ta->bits == 128 ? bt.u128 : nullptr;
	  if (ut)
	    r = Value (fold_convert (gcc_type (ut), r.t), ut);
	}
      return r;
    }
  /* String concatenation.  */
  if (op == T_PLUS && ta->kind == TK_STRING)
    {
      if (tb->kind != TK_STRING)
	{
	  error_at (loc, "cannot add %qs to a string; use string "
			 "interpolation or %<.str()%>", b.type->name.c_str ());
	  return error_value ();
	}
      return Value (build_call_n (rt ("__v_string_concat"), 2, a.t, b.t),
		    bt.string);
    }
  /* Pointer arithmetic, also `n + p`, as with the official compiler.  */
  if (op == T_PLUS && is_integer (ta) && is_pointer (tb))
    return build_binop (fc, op, b, a, loc);
  if (is_pointer (ta) && (op == T_PLUS || op == T_MINUS))
    {
      /* The official compiler warns about it, but has none of voidptrs.  */
      if (fc.unsafe_depth == 0
	  && unsafe_rule (fc, loc,
			  unless_generic (fc, ta->kind == TK_PTR
					      ? Upstream::warning
					      : Upstream::error),
			  "pointer arithmetic is only allowed in %<unsafe%> "
			  "blocks"))
	return error_value ();
      tree et = ta->kind == TK_PTR ? gcc_type (ta->elem)
				   : unsigned_char_type_node;
      tree esz = (et == void_type_node) ? size_one_node : TYPE_SIZE_UNIT (et);
      if (is_pointer (tb) && op == T_MINUS)
	{
	  tree d = fold_build2 (POINTER_DIFF_EXPR, ptrdiff_type_node,
				a.t, fold_convert (TREE_TYPE (a.t), b.t));
	  d = fold_build2 (EXACT_DIV_EXPR, ptrdiff_type_node, d,
			   fold_convert (ptrdiff_type_node, esz));
	  return Value (fold_convert (gcc_type (bt.int_), d), bt.int_);
	}
      if (!is_integer (tb))
	{
	  error_at (loc, "invalid pointer arithmetic");
	  return error_value ();
	}
      tree off = fold_build2 (MULT_EXPR, sizetype,
			      fold_convert (sizetype, default_literal (b).t),
			      esz);
      if (op == T_MINUS)
	off = fold_build1 (NEGATE_EXPR, sizetype, off);
      return Value (fold_build_pointer_plus (a.t, off), a.type);
    }
  /* Flag enums.  */
  if ((op == T_PIPE || op == T_AMP || op == T_CARET) && ta->kind == TK_ENUM)
    {
      if (tb->kind == TK_INT_LIT)
	b = Value (fold_convert (gcc_type (ta), b.t), a.type);
      tree_code code = op == T_PIPE ? BIT_IOR_EXPR : op == T_AMP
		       ? BIT_AND_EXPR : BIT_XOR_EXPR;
      return Value (fold_build2 (code, gcc_type (ta), a.t,
				 fold_convert (gcc_type (ta), b.t)), a.type);
    }
  (void) is_flag_enum;
  bool bits = op == T_AMP || op == T_PIPE || op == T_CARET;
  if (!is_numeric (ta) || !is_numeric (tb) || ta->is_char || tb->is_char
      || (bits && (is_float (ta) || is_float (tb))))
    {
      error_at (loc, "invalid operands to %qs: %qs and %qs",
		tok_kind_name (op), a.type->name.c_str (),
		b.type->name.c_str ());
      return error_value ();
    }
  /* The result has the type that the official compiler gives it, and a
     quotient or a remainder is computed without a sign where that type and
     the left operand have none, but for that of a u64 by an i64.  */
  if (VType *mt = flag_v_issue_compatible
		  && (op == T_PLUS || op == T_MINUS || op == T_STAR
		      || op == T_SLASH || op == T_PERCENT || op == T_AMP
		      || op == T_PIPE || op == T_CARET)
		  ? mixed_int_type (a.type, b.type) : nullptr)
    {
      VType *calc = mt;
      if (op == T_SLASH || op == T_PERCENT)
	calc = TYPE_UNSIGNED (gcc_type (mt)) && TYPE_UNSIGNED (gcc_type (ta))
	       && !(ta == bt.u64 && tb == bt.i64) ? bt.u64 : bt.i64;
      Value r = build_binop (fc, op,
			     Value (fold_convert (gcc_type (calc), a.t), calc),
			     Value (fold_convert (gcc_type (calc), b.t), calc),
			     loc);
      return r.ok () ? Value (fold_convert (gcc_type (mt), r.t), mt) : r;
    }
  VType *ct = common_type (a.type, b.type);
  if (!ct)
    {
      error_at (loc, "mismatched types %qs and %qs", a.type->name.c_str (),
		b.type->name.c_str ());
      return error_value ();
    }
  ct = arith_type (a, b, ct);
  /* Two untyped literals: fold in a wide type and stay untyped.  */
  bool lit = ct->kind == TK_INT_LIT || ct->kind == TK_FLOAT_LIT;
  VType *calc = ct;
  if (ct->kind == TK_INT_LIT)
    calc = bt.i64;
  else if (ct->kind == TK_FLOAT_LIT)
    calc = bt.f64;
  /* As with the official compiler, an integer literal that the integer of
     the other operand, narrower than 32 bits, cannot hold makes it an
     operation of ints: 300 + u8(120) is 420.  */
  else if (unalias (ct)->kind == TK_INT && unalias (ct)->bits < 32)
    {
      Value *l = ta->kind == TK_INT_LIT ? &a
		 : tb->kind == TK_INT_LIT ? &b : nullptr;
      if (l && TREE_CODE (l->t) == INTEGER_CST
	  && !int_fits_type_p (l->t, gcc_type (ct)))
	calc = bt.int_;
    }
  a = convert_to (fc, a, calc, loc);
  b = convert_to (fc, b, calc, loc);
  if (!a.ok () || !b.ok ())
    return error_value ();
  tree gt = gcc_type (calc);
  bool fl = unalias (calc)->kind == TK_FLOAT;
  Value r;
  switch (op)
    {
    case T_PLUS:
      r = Value (fold_build2 (PLUS_EXPR, gt, a.t, b.t), calc);
      break;
    case T_MINUS:
      r = Value (fold_build2 (MINUS_EXPR, gt, a.t, b.t), calc);
      break;
    case T_STAR:
      r = Value (fold_build2 (MULT_EXPR, gt, a.t, b.t), calc);
      break;
    case T_SLASH:
      if (fl)
	r = Value (fold_build2 (RDIV_EXPR, gt, a.t, b.t), calc);
      else
	r = int_div (fc, op, a.t, b.t, calc, loc);
      break;
    case T_PERCENT:
      if (fl)
	{
	  error_at (loc, "%<%%%> is not defined for floats; use "
			 "math.fmod");
	  return error_value ();
	}
      r = int_div (fc, op, a.t, b.t, calc, loc);
      break;
    case T_AMP:
      r = Value (fold_build2 (BIT_AND_EXPR, gt, a.t, b.t), calc);
      break;
    case T_PIPE:
      r = Value (fold_build2 (BIT_IOR_EXPR, gt, a.t, b.t), calc);
      break;
    case T_CARET:
      r = Value (fold_build2 (BIT_XOR_EXPR, gt, a.t, b.t), calc);
      break;
    case T_POW:
      if (fl)
	r = Value (fold_convert (gt, build_call_n (rt ("__v_fpow"), 2,
						   fold_convert
						     (double_type_node, a.t),
						   fold_convert
						     (double_type_node, b.t))),
		   calc);
      else if (unalias (calc)->is_signed)
	r = Value (fold_convert (gt, build_call_n (rt ("__v_ipow"), 2,
						   fold_convert
						     (gcc_type (bt.i64), a.t),
						   fold_convert
						     (gcc_type (bt.i64), b.t))),
		   calc);
      else
	r = Value (fold_convert (gt, build_call_n (rt ("__v_upow"), 2,
						   fold_convert
						     (gcc_type (bt.u64), a.t),
						   fold_convert
						     (gcc_type (bt.u64), b.t))),
		   calc);
      break;
    default:
      error_at (loc, "unsupported operator %qs", tok_kind_name (op));
      return error_value ();
    }
  if (lit && r.ok ())
    r.type = ct;
  return r;
}

/* ---------------------------------------------------------------------
   Casts.  */

/* V keeps local fixed arrays on the stack, so outside unsafe code (and
   outside .c.v files) it refuses a reference to one, or to its elements,
   unless the reference is only lent to a call.  X is the operand of `&`.
   Returns false after reporting.  */

bool
fixed_array_ref_ok (FnCtx &fc, Expr *x)
{
  /* As with the official compiler, a translated file needs an unsafe
     block of its own for it too.  */
  if (fc.unsafe_depth > fc.unsafe_auto)
    return true;
  if (fc.file && fc.file->path.size () >= 4
      && fc.file->path.compare (fc.file->path.size () - 4, 4, ".c.v") == 0)
    return true;
  Expr *r = x;
  while (r && (r->kind == E_PAREN || r->kind == E_INDEX) && r->a)
    r = r->a;
  if (!r || r->kind != E_IDENT || !r->targs.empty ())
    return true;
  /* Globals and constants have static storage.  */
  LocalVar *lv = fc.lookup_var (r->name);
  if (!lv || !lv->type)
    return true;
  VType *t = lv->type;
  if (t->kind == TK_PTR)
    t = t->elem;
  else
    t = unalias (t);
  if (!t || unalias (t)->kind != TK_FIXED)
    return true;
  error_at (r->loc, "cannot reference fixed array %qs outside %<unsafe%> "
	    "blocks as it is supposed to be stored on stack", r->name.c_str ());
  return false;
}

/* The operand of the index expression IX, lowered to learn its type and
   whether it may be modified.  */

static Value
index_base (FnCtx &fc, Expr *ix)
{
  fc.push_stmts ();
  bool saved = fc.discard;
  fc.discard = true;
  Value b = lower_lvalue (fc, ix->a);
  fc.discard = saved;
  fc.pop_stmts ();
  return b;
}

/* As the official V compiler does, refuse outside unsafe to take the
   address X of a map value or of what one holds, and that of an element
   of a mutable dynamic array, or of a field of one, which the official
   compiler allows: the map or the array moves them when it grows.  */

static bool
element_address_ok (FnCtx &fc, Expr *x)
{
  if (fc.unsafe_depth > 0)
    return true;
  bool field = false, element = false;
  for (Expr *p = x; p; p = p->a)
    {
      if (p->kind == E_SELECTOR)
	{
	  if (!element)
	    field = true;
	  continue;
	}
      if (p->kind != E_INDEX)
	{
	  if (p->kind == E_PAREN)
	    continue;
	  break;
	}
      if (p->b && p->b->kind == E_RANGE)
	continue;
      Value b = index_base (fc, p);
      if (!b.ok ())
	return true;
      VType *raw = b.type, *t = raw;
      int depth = 0;
      while (unalias (t)->kind == TK_PTR)
	{
	  t = unalias (t)->elem;
	  depth++;
	}
      VType *u = unalias (t);
      if (u->kind == TK_MAP)
	{
	  error_at (p->loc, "cannot take the address of map values outside "
		    "%<unsafe%>");
	  return false;
	}
      if (element)
	continue;
      element = true;
      Expr *base = p->a;
      while (base->kind == E_PAREN)
	base = base->a;
      if (u->kind == TK_ARRAY
	  && (field || (raw == unalias (raw) && base->kind == E_IDENT))
	  && unalias (u->elem)->kind != TK_PTR && (depth > 0 || b.is_mut)
	  && unsafe_rule (fc, p->loc,
			  field ? Upstream::none
			  : unless_generic (fc, Upstream::error),
			  "cannot take the address of mutable array "
			  "elements outside unsafe blocks"))
	return false;
    }
  return true;
}

/* Warn, like V, when the constant value of ARG, cast to the enum E in
   unsafe code, names no member of E (for a flag enum, sets a bit that no
   member has).  */

static void
warn_invalid_enum_cast (FnCtx &fc, VType *e, Expr *arg, location_t loc)
{
  TypeCtx ctx;
  ctx.mod = fc.mod;
  ctx.file = fc.file;
  ctx.subst = &fc.subst;
  bool ok = true;
  long long v = const_int_value (arg, ctx, &ok);
  if (!ok)
    return;
  resolve_enum (e);
  bool valid = false;
  if (e->en->is_flag)
    {
      unsigned long long mask = 0;
      for (long long m : e->en->values)
	mask |= (unsigned long long) m;
      valid = v >= 0 && ((unsigned long long) v & ~mask) == 0;
    }
  else
    for (long long m : e->en->values)
      valid |= m == v;
  if (!valid)
    warning_at (loc, 0, "%lld does not represent a value of enum %s", v,
		type_name (e).c_str ());
}

/* Whether E, a part of the operand of `&`, gives a value that is no
   place, which has no address, as the official compiler has it: a call,
   a literal, an operation, a match, an or-block, an `as` of no place, or
   what an if gives; with DIRECT, as the operand itself, not a conversion,
   which `&` takes to the heap.  */

static bool
value_operand_p (FnCtx &fc, Expr *e, bool direct = false)
{
  e = strip_parens (e);
  VType *t = nullptr;
  switch (e->kind)
    {
    case E_CALL:
      return !direct || !(e->a && is_type_expr (fc, e->a, &t) && t);
    case E_INT: case E_FLOAT: case E_BOOL: case E_STRING: case E_INTERP:
    case E_CHAR: case E_INFIX: case E_POSTFIX: case E_MATCH: case E_IF:
    case E_STRUCT_INIT: case E_ARRAY_LIT: case E_MAP_LIT:
    case E_ARRAY_INIT:
      return true;
    case E_PREFIX:
      return e->op != T_STAR && e->op != T_AMP;
    case E_OR:
      return e->or_kind == OR_BLOCK;
    case E_AS:
      {
	/* What a reference to a sum refers to is a place.  */
	VType *at = e->a ? expr_type_quiet (fc, e->a) : nullptr;
	if (at && !is_error (at) && unalias (at)->kind == TK_PTR)
	  return false;
	return e->a && value_operand_p (fc, e->a);
      }
    default:
      return false;
    }
}

/* Whether X, the operand of `&`, is no place whose address may be taken,
   as the official compiler has it, which refuses it: a value that
   value_operand_p says is none, or a field or an element of one, or of
   what `as` makes of a sum, that is not reached through a reference.  */

static bool
unaddressable_p (FnCtx &fc, Expr *x)
{
  x = strip_parens (x);
  while ((x->kind == E_SELECTOR || x->kind == E_INDEX) && x->a)
    {
      VType *bt_ = expr_type_quiet (fc, x->a);
      if (bt_ && !is_error (bt_) && unalias (bt_)->kind == TK_PTR)
	return false;
      x = strip_parens (x->a);
      if (x->kind != E_SELECTOR && x->kind != E_INDEX)
	return x->kind == E_AS || value_operand_p (fc, x);
    }
  return false;
}

/* V, the value of ARG of a cast to a reference to T, as the cast takes
   it: as with the official compiler, `&u8(&a)` of a dynamic array A, to a
   reference to anything but an array, refers to its elements.  A
   reference to an array as such, and `&[]u8(&a)`, keep its address.  */

static Value
array_cast_source (FnCtx &fc, VType *t, Value v, Expr *arg)
{
  Expr *sa = strip_parens (arg);
  VType *vu = unalias (v.type);
  if (unalias (t)->kind == TK_ARRAY || sa->kind != E_PREFIX
      || sa->op != T_AMP || vu->kind != TK_PTR || !vu->elem
      || unalias (vu->elem)->kind != TK_ARRAY)
    return v;
  tree hdr = build_simple_mem_ref (save_to_tmp (fc, v.t));
  return Value (arr_field (hdr, "data"), bt.voidptr);
}

/* Whether E is a type conversion, T(x) or &T(x).  */

static bool
is_conversion (FnCtx &fc, Expr *e)
{
  if (e->kind == E_PREFIX && e->op == T_AMP && e->a)
    e = strip_parens (e->a);
  VType *t = nullptr;
  return e->kind == E_CALL && e->args.size () == 1 && e->a
	 && is_type_expr (fc, e->a, &t) && t;
}

/* Whether a pointer to A may become a pointer to B in safe code: they
   point to the same type, or both to bytes, or to such pointers.  */

static bool
compatible_pointees (VType *a, VType *b)
{
  VType *ua = unalias (a), *ub = unalias (b);
  if (ua == ub)
    return true;
  if (ua->kind == TK_INT && ub->kind == TK_INT && ua->bits == 8
      && ub->bits == 8)
    return true;
  if (ua->kind == TK_PTR && ub->kind == TK_PTR)
    return compatible_pointees (ua->elem, ub->elem);
  return false;
}

/* Check the conversion of the value V of ARG to TO, a pointer or function
   type, outside unsafe code and the code that keeps the rules of C: as V's
   documentation has "conversion to pointer from an incompatible type" need
   unsafe, a number does not become a reference, nor a voidptr or a
   reference to another type, an array or a string a reference, and a
   pointer or a number does not become a function.  Anything becomes a
   voidptr, as with the official V compiler: nothing is read or written
   through a voidptr without a conversion to a reference, which unsafe code
   does.  The official compiler refuses only numbers and strings becoming
   references, and warns about numbers becoming functions and about voidptr
   variables becoming references to other types than structs and
   interfaces, only where the conversion is written `&T(x)`, as AMP tells,
   and not as that of a charptr.  Returns false after reporting an
   error.  */

static bool
conversion_ok (FnCtx &fc, VType *to, const Value &v, Expr *arg,
	       location_t loc, bool amp = false)
{
  if (fc.unsafe_depth > 0 || translated_code (fc) || v.unsafe_value)
    return true;
  Expr *op = strip_parens (arg);
  if (c_interop_code (fc) && op && (op->kind == E_NIL || integer_zerop (v.t)))
    return true;
  if (op && op->kind == E_UNSAFE)
    return true;
  VType *ut = unalias (to), *uf = unalias (v.type);
  bool from_int = is_integer (uf) || uf->kind == TK_INT_LIT
		  || uf->kind == TK_ENUM;
  std::string tn = type_name (to), fn = type_name (v.type);
  switch (ut->kind)
    {
    case TK_PTR:
      if (from_int)
	return !unsafe_rule (fc, loc, amp || to->kind == TK_ALIAS
			     ? unless_generic (fc, Upstream::error)
			     : Upstream::none,
			     "cannot cast a number to %qs outside "
			     "%<unsafe%>", tn.c_str ());
      if (uf->kind == TK_STRING)
	{
	  error_at (loc, "cannot cast %qs to %qs outside %<unsafe%>",
		    fn.c_str (), tn.c_str ());
	  return false;
	}
      if (uf->kind == TK_VOIDPTR)
	{
	  VType *pt = unalias (ut->elem);
	  bool named = op && (op->kind == E_IDENT || is_conversion (fc, op));
	  return !unsafe_rule (fc, loc,
			       pt->kind != TK_STRUCT && pt->kind != TK_IFACE
			       && named && amp
			       ? unless_generic (fc, Upstream::warning)
			       : Upstream::none,
			       "casting %qs to %qs is only allowed in "
			       "%<unsafe%> code", fn.c_str (), tn.c_str ());
	}
      if (uf->kind == TK_ARRAY || uf->kind == TK_FN
	  || (uf->kind == TK_PTR && !compatible_pointees (uf->elem,
							  ut->elem)))
	return !unsafe_rule (fc, loc,
			     amp && uf->kind == TK_PTR
			     && unalias (uf->elem)->kind == TK_STRUCT
			     && unalias (ut->elem)->kind == TK_STRUCT
			     ? unless_generic (fc, Upstream::warning)
			     : Upstream::none,
			     "cannot cast %qs to %qs outside %<unsafe%>",
			     fn.c_str (), tn.c_str ());
      return true;
    case TK_FN:
      if (uf->kind == TK_NIL && !v.unsafe_value)
	return !unsafe_rule (fc, loc, op && op->kind == E_NIL
				      ? unless_generic (fc, Upstream::error)
				      : Upstream::none,
			     "%<nil%> is only allowed in %<unsafe%> code");
      if (from_int)
	return !stricter_rule (loc, Upstream::warning,
			       "casting a number to the function type %qs is "
			       "only allowed in %<unsafe%> code", tn.c_str ());
      if (uf->kind == TK_VOIDPTR || uf->kind == TK_PTR)
	return !unsafe_rule (fc, loc, Upstream::none,
			     "cannot cast %qs to %qs outside %<unsafe%>",
			     fn.c_str (), tn.c_str ());
      if (uf->kind != TK_FN && uf->kind != TK_NIL)
	{
	  error_at (loc, "cannot cast %qs to %qs outside %<unsafe%>",
		    fn.c_str (), tn.c_str ());
	  return false;
	}
      /* As with the official compiler, a function of another signature,
	 whatever its parameters and result are.  */
      if (uf->kind == TK_FN && uf != ut)
	{
	  bool same = uf->params.size () == ut->params.size ()
		      && unalias (uf->ret) == unalias (ut->ret)
		      && uf->variadic == ut->variadic;
	  for (size_t i = 0; same && i < uf->params.size (); i++)
	    {
	      bool fm = i < uf->param_mut.size () && uf->param_mut[i];
	      bool tm = i < ut->param_mut.size () && ut->param_mut[i];
	      /* But, as with that compiler, a reference and a `mut` parameter
		 are alike; only unsafe code makes a function that changes
		 what it is given one that is given it to read.  */
	      if (fm != tm)
		{
		  VType *a = referred_type (uf->params[i], fm);
		  same = a && a != bt.err
			 && a == referred_type (ut->params[i], tm)
			 && (tm || flag_v_issue_compatible);
		}
	      else
		same = unalias (uf->params[i]) == unalias (ut->params[i]);
	    }
	  if (!same)
	    {
	      error_at (loc, "casting a function value from one function "
			"signature, to another function signature, should be "
			"done inside %<unsafe{}%> blocks");
	      return false;
	    }
	}
      return true;
    default:
      return true;
    }
}

/* Check the cast &T(ARG) of the value V of ARG outside unsafe code, as
   conversion_ok does, with the messages of the official V compiler for
   null and numbers.  Returns false after reporting an error.  */

bool
pointer_cast_ok (FnCtx &fc, VType *t, Value v, Expr *arg, location_t loc)
{
  if (fc.unsafe_depth > 0 || translated_code (fc))
    return true;
  Expr *op = strip_parens (arg);
  if (c_interop_code (fc) && (op->kind == E_NIL || integer_zerop (v.t)))
    return true;
  if (op->kind == E_UNSAFE)
    return true;
  std::string tn = type_name (ptr_to (t));
  VType *ub = unalias (t), *uv = unalias (v.type);
  if (op->kind == E_NIL)
    return !unsafe_rule (fc, op->loc, unless_generic (fc, Upstream::error),
			 "%<nil%> is only allowed in %<unsafe%> code");
  if (uv->kind == TK_NIL && !v.unsafe_value)
    return !unsafe_rule (fc, op->loc, Upstream::none,
			 "%<nil%> is only allowed in %<unsafe%> code");
  bool is_struct = ub->kind == TK_STRUCT;
  if (is_integer (uv) || is_float (uv) || uv->kind == TK_INT_LIT
      || uv->kind == TK_FLOAT_LIT)
    {
      if (op->kind == E_INT && TREE_CODE (v.t) == INTEGER_CST
	  && integer_zerop (v.t))
	return !unsafe_rule (fc, loc, unless_generic (fc, Upstream::error),
			     "cannot null cast %s, use %<%s(unsafe { nil })%>",
			     is_struct ? "a struct pointer" : "a pointer",
			     tn.c_str ());
      else if (is_struct)
	/* The official V compiler lets a computed address, such as
	   &Entry(u64(buffer) + offset), become a reference to a struct.  */
	return !unsafe_rule (fc, loc,
			     (op->kind == E_INT || op->kind == E_IDENT)
			     && !c_interop_code (fc)
			     ? unless_generic (fc, Upstream::error)
			     : Upstream::none,
			     "cannot cast %qs to a struct pointer outside "
			     "%<unsafe%>", type_name (v.type).c_str ());
      else
	/* The official compiler does not know what a C constant is, such as
	   C.EOF, and lets .c.v files cast any number.  */
	return !unsafe_rule (fc, loc, c_interop_code (fc)
				      || (op->kind == E_SELECTOR && op->a
					  && op->a->kind == E_IDENT
					  && op->a->name == "C")
			     ? Upstream::none
			     : unless_generic (fc, Upstream::error),
			     "cannot cast a number to %qs outside %<unsafe%>",
			     tn.c_str ());
    }
  return conversion_ok (fc, ptr_to (t), v, arg, loc, true);
}

static Value cast_value (FnCtx &fc, VType *to, Value v, Expr *arg,
			location_t loc);

/* A comparison E of A and B, one of them a sum value that a match branch
   of several variants narrows and the other no sum: as with the official
   V compiler, the comparison of the variant that the sum holds.  Its
   value has a null tree when E is no such comparison.  */

Value
compare_narrowed_sum (FnCtx &fc, Expr *e, Value a, Value b)
{
  Value none;
  if (!a.ok () || !b.ok ()
      || (e->op != T_EQ && e->op != T_NE && e->op != T_LT && e->op != T_LE
	  && e->op != T_GT && e->op != T_GE))
    return none;
  bool sum_left = unalias (a.type)->kind == TK_SUM;
  Value &sv = sum_left ? a : b;
  Value &ov = sum_left ? b : a;
  Expr *sx = sum_left ? e->a : e->b;
  Expr *ox = sum_left ? e->b : e->a;
  std::string vp;
  if (unalias (sv.type)->kind != TK_SUM || unalias (ov.type)->kind == TK_SUM
      || !expr_path (sx, vp))
    return none;
  const std::vector<int> *vset = fc.find_variant_set (vp);
  if (!vset)
    return none;
  VType *st = unalias (sv.type);
  const std::vector<VType *> &vs = sum_variants (st);
  tree s = sv.lvalue ? sv.t : save_to_tmp (fc, sv.t);
  /* A literal takes the type of each variant; anything else is evaluated
     once.  */
  bool literal = ov.type->kind == TK_INT_LIT || ov.type->kind == TK_FLOAT_LIT;
  if (!literal)
    ov = Value (save_to_tmp (fc, ov.t), ov.type);
  tree res = fc.tmp (boolean_type_node);
  tree sw = build_panic ("the value is not one of the variants of its match "
			 "branch any more", e->loc);
  for (size_t n = vset->size (); n-- > 0;)
    {
      int i = (*vset)[n];
      if (i < 0 || (size_t) i >= vs.size () || !vs[i])
	continue;
      Value pv (sum_payload (s, st, i), vs[i]);
      pv.lvalue = true;
      pv.sum_payload = sv.is_mut && sv.lvalue;
      if (sv.lvalue)
	pv.held_in = tree_cons (build_int_cst (unsigned_type_node, i),
				sum_tag (s), sv.held_in);
      fc.push_stmts ();
      Value o = literal ? lower_expr (fc, ox, vs[i]) : ov;
      Value c = sum_left ? build_binop (fc, e->op, pv, o, e->loc)
			 : build_binop (fc, e->op, o, pv, e->loc);
      tree body = fc.pop_stmts ();
      if (!c.ok ())
	return error_value ();
      append_to_statement_list (build2 (MODIFY_EXPR, boolean_type_node, res,
					fold_convert (boolean_type_node, c.t)),
				&body);
      sw = build3 (COND_EXPR, void_type_node,
		   build2 (EQ_EXPR, boolean_type_node, sum_tag (s),
			   build_int_cst (unsigned_type_node, i)),
		   body, sw);
    }
  fc.add (sw);
  return Value (res, bt.bool_);
}


/* The map V with its values converted to those of the map type TO, in a
   new map.  */

static Value
convert_map_values (FnCtx &fc, const Value &v, VType *to, location_t loc)
{
  VType *f = unalias (v.type), *t = unalias (to);
  tree ks = elem_size_tree (t->elem), vs = elem_size_tree (t->elem2);
  tree ki = build_int_cst (integer_type_node,
			   unalias (t->elem)->kind == TK_STRING);
  tree src = fc.tmp (ptr_type_node), m = fc.tmp (ptr_type_node);
  v_mark_addressable (m);
  fc.add (build2 (MODIFY_EXPR, ptr_type_node, src,
		  fold_convert (ptr_type_node, v.t)));
  fc.add (build2 (MODIFY_EXPR, ptr_type_node, m,
		  build_call_n (rt ("__v_map_new"), 3, ks, vs, ki)));
  tree idx = fc.make_var (v_int_type (), "i");
  tree kp = fc.make_var (ptr_type_node, "kp");
  tree vp = fc.make_var (ptr_type_node, "vp");
  v_mark_addressable (kp);
  v_mark_addressable (vp);
  fc.add (build2 (MODIFY_EXPR, v_int_type (), idx, isize_cst (0)));
  tree top = local_label (fc), brk = local_label (fc);
  fc.add (build1 (LABEL_EXPR, void_type_node, top));
  fc.add (build2 (MODIFY_EXPR, v_int_type (), idx,
		  build_call_n (rt ("__v_map_next"), 4, src, idx,
				build_fold_addr_expr (kp),
				build_fold_addr_expr (vp))));
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (LT_EXPR, boolean_type_node, idx, isize_cst (0)),
		  build1 (GOTO_EXPR, void_type_node, brk),
		  build_empty_stmt (loc)));
  Value el (build_simple_mem_ref (fold_convert (build_pointer_type
						  (gcc_type (f->elem2)), vp)),
	    f->elem2);
  Value c = convert_to (fc, el, t->elem2, loc);
  if (!c.ok ())
    return error_value ();
  tree tmp = fc.tmp (gcc_type (t->elem2));
  v_mark_addressable (tmp);
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, c.t));
  fc.add (build_call_n (rt ("__v_map_set"), 6, build_fold_addr_expr (m), kp,
			build_fold_addr_expr (tmp), ks, vs, ki));
  fc.add (build1 (GOTO_EXPR, void_type_node, top));
  fc.add (build1 (LABEL_EXPR, void_type_node, brk));
  return Value (fold_convert (gcc_type (to), m), to);
}

/* Whether a cast of the array FROM to the array TO converts its elements:
   boxes them, or the elements of its elements, in interfaces or sums.  */

static bool
array_cast_converts (VType *from, VType *to)
{
  VType *uf = unalias (from), *ut = unalias (to);
  if (ut->kind != TK_ARRAY
      || (uf->kind != TK_ARRAY && uf->kind != TK_FIXED))
    return false;
  if (elems_to_iface (from, ut->elem))
    return true;
  if (unalias (uf->elem) == unalias (ut->elem))
    return false;
  return array_cast_converts (uf->elem, ut->elem);
}

/* &IFACE(V) of a voidptr V, for which the official compiler makes an interface
   that holds the voidptr, whatever IFACE declares: its methods are not there,
   and its fields read as zeros, after V.  */

static Value
voidptr_iface (FnCtx &fc, const Value &v, VType *iface, VType *to)
{
  VType *ui = unalias (iface);
  resolve_iface (ui);
  tree size = TYPE_SIZE_UNIT (ptr_type_node);
  for (auto &fi : ui->iface->fields)
    size = fold_build2 (MAX_EXPR, sizetype, size,
			TYPE_SIZE_UNIT (gcc_type (fi.type)));
  tree box = save_to_tmp (fc, fold_convert (ptr_type_node,
					    build_alloc (size)));
  fc.add (build2 (MODIFY_EXPR, ptr_type_node,
		  build_simple_mem_ref (fold_convert
					(build_pointer_type (ptr_type_node),
					 box)),
		  fold_convert (ptr_type_node, v.t)));
  tree gt = gcc_iface_type ();
  vec<constructor_elt, va_gc> *ce = NULL;
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "_object"), box);
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "_itab"),
			  fold_convert (ptr_type_node,
					build_fold_addr_expr
					  (itab_decl (bt.voidptr, ui))));
  Value i (build_constructor (gt, ce), iface);
  return Value (fold_convert (gcc_type (to), heap_box (fc, i).t), to);
}

Value
lower_cast (FnCtx &fc, VType *to, Expr *arg, location_t loc)
{
  /* `?M(x)` of an alias M of an option is that option, as with the
     official compiler, rather than an option of one.  */
  if (to && to->kind == TK_OPTION && to->elem
      && to->elem->kind == TK_ALIAS && unalias (to->elem)->kind == TK_OPTION)
    to = unalias (to->elem);
  /* `M(x)` of one needs to be `?M(x)`, as with the official compiler.  */
  else if (to && to->kind == TK_ALIAS && unalias (to)->kind == TK_OPTION)
    {
      error_at (loc, "alias to Option type requires to be used as Option "
		     "type (%<?%s(...)%>)", to->name.c_str ());
      return error_value ();
    }
  if (refuse_bare_iface (to, loc))
    return error_value ();
  VType *ut = unalias (to);
  /* As with the official compiler, `?[]T([])` does not give the empty
     array its type, unlike `[]T([])` and the payload of an option
     elsewhere.  */
  if (ut->kind == TK_OPTION && ut->elem
      && unalias (ut->elem)->kind == TK_ARRAY)
    {
      Expr *x = strip_parens (arg);
      if (x->kind == E_ARRAY_LIT && x->args.empty () && !x->type)
	{
	  error_at (x->loc, "cannot infer the type of an empty array; use "
			    "%<[]Type{}%>");
	  return error_value ();
	}
    }
  /* As V's documentation has it, an integer cast of a mutable struct
     parameter, which refers to the caller's struct, is that struct's
     address.  */
  if (ut->kind == TK_INT && strip_parens (arg)->kind == E_IDENT)
    if (LocalVar *lv = fc.lookup_var (strip_parens (arg)->name))
      if (lv->is_ref && lv->decl && lv->type
	  && unalias (lv->type)->kind == TK_STRUCT
	  && ((lv->is_param && lv->is_mut_param) || lv->captured_ref))
	{
	  lv->used = true;
	  return Value (fold_convert (gcc_type (to), lv->decl), to);
	}
  /* Sum(v) of the variable of `$for v in Sum.variants`: the sum holding
     the default of that variant, as with the official compiler.  */
  if (arg->kind == E_IDENT && fc.ct.count (arg->name)
      && fc.ct[arg->name].kind == "variant" && fc.ct[arg->name].type
      && ut->kind == TK_SUM)
    {
      Value d = default_value (fc, fc.ct[arg->name].type, loc);
      if (!d.ok ())
	return d;
      return convert_to (fc, d, to, loc);
    }
  /* As with V's C back end, arithmetic on integers narrower than 32 bits
     is done in 32 bits: int(a + b) of two u8 does not wrap.  */
  if (ut->kind == TK_INT && arg->kind == E_INFIX
      && (arg->op == T_PLUS || arg->op == T_MINUS || arg->op == T_STAR
	  || arg->op == T_SHL))
    {
      fc.push_stmts ();
      bool saved = fc.discard;
      fc.discard = true;
      Value pa = lower_expr (fc, arg->a), pb = lower_expr (fc, arg->b);
      fc.discard = saved;
      fc.pop_stmts ();
      auto narrow = [] (const Value &x) {
	VType *u = x.ok () ? unalias (x.type) : nullptr;
	return u && ((u->kind == TK_INT && u->bits < 32 && !u->is_rune
		      && !u->is_char)
		     || u->kind == TK_INT_LIT);
      };
      if (pa.ok () && pb.ok () && narrow (pa) && narrow (pb)
	  && (unalias (pa.type)->kind == TK_INT
	      || unalias (pb.type)->kind == TK_INT)
	  && ut->bits > unalias (unalias (pa.type)->kind == TK_INT
				 ? pa.type : pb.type)->bits)
	{
	  Value la = lower_expr (fc, arg->a), lb = lower_expr (fc, arg->b);
	  tree i32t = gcc_type (bt.i32);
	  Value a (la.ok () ? fold_convert (i32t, la.t) : error_mark_node,
		   bt.i32);
	  Value b (lb.ok () ? fold_convert (i32t, lb.t) : error_mark_node,
		   bt.i32);
	  if (la.ok () && lb.ok ())
	    {
	      Value r = build_binop (fc, arg->op, a, b, loc);
	      if (r.ok ())
		return Value (fold_convert (gcc_type (to), r.t), to);
	    }
	}
    }
  VType *want = ut->kind == TK_SUM || ut->kind == TK_IFACE
		|| ut->kind == TK_OPTION ? nullptr : to;
  /* `?Color(.red)`: the shorthand of the enum of the option or the sum;
     `?T(x or { none })`: an or block that may give an option;
     `?[]u8([1, 2])`, `?map[K]V({})`: literals of the payload.  */
  if (!want && (strip_parens (arg)->kind == E_ENUM_VAL
		|| (ut->kind == TK_OPTION && strip_parens (arg)->kind == E_OR
		    && strip_parens (arg)->or_kind == OR_BLOCK)
		|| (ut->kind == TK_OPTION
		    && (strip_parens (arg)->kind == E_ARRAY_LIT
			|| strip_parens (arg)->kind == E_MAP_LIT))))
    want = to;
  /* `int(if c { x } else { y })' of floats or bools converts what the
     branches give, which an integer is not expected of.  */
  if (want && ut->kind == TK_INT && (strip_parens (arg)->kind == E_IF
				     || strip_parens (arg)->kind == E_MATCH))
    if (VType *bt_ = expr_type_quiet (fc, strip_parens (arg)))
      if (unalias (bt_)->kind == TK_FLOAT || unalias (bt_)->kind == TK_BOOL
	  || unalias (bt_)->kind == TK_FLOAT_LIT)
	want = nullptr;
  /* voidptr(p) of a reference P that a condition narrows to what it
     refers to is the reference, as with the official compiler.  */
  std::string ppath;
  Value v;
  if (ut->kind == TK_VOIDPTR && expr_path (arg, ppath) && fc.find_cast (ppath))
    {
      std::string saved_uncast = fc.uncast_path;
      fc.uncast_path = ppath;
      v = lower_expr (fc, arg, want);
      fc.uncast_path = saved_uncast;
      if (v.ok () && unalias (v.type)->kind != TK_PTR)
	v = Value ();
    }
  if (!v.ok ())
    v = lower_expr (fc, arg, want);
  if (!v.ok ())
    return error_value ();
  /* A sum value that a match branch of several variants narrows: as with
     the official V compiler, the conversion of the variant that it
     holds, also to another sum that has those variants.  */
  std::string vp;
  const std::vector<int> *vset = nullptr;
  if (unalias (v.type)->kind == TK_SUM && unalias (v.type) != ut
      && (ut->kind != TK_SUM || sum_variant_index (ut, v.type) < 0)
      && ut->kind != TK_IFACE && ut->kind != TK_OPTION
      && ut->kind != TK_RESULT && expr_path (arg, vp))
    vset = fc.find_variant_set (vp);
  if (vset)
    {
      VType *st = unalias (v.type);
      const std::vector<VType *> &vs = sum_variants (st);
      tree s = v.lvalue ? v.t : save_to_tmp (fc, v.t);
      tree res = fc.tmp (gcc_type (to));
      /* Another variant, which the value was since replaced with.  */
      tree sw = build_panic ("the value is not one of the variants of its "
			     "match branch any more", loc);
      for (size_t n = vset->size (); n-- > 0;)
	{
	  int i = (*vset)[n];
	  if (i < 0 || (size_t) i >= vs.size () || !vs[i])
	    continue;
	  Value pv (sum_payload (s, st, i), vs[i]);
	  pv.lvalue = true;
	  pv.sum_payload = v.is_mut && v.lvalue;
	  if (v.lvalue)
	    pv.held_in = tree_cons (build_int_cst (unsigned_type_node, i),
				    sum_tag (s), v.held_in);
	  fc.push_stmts ();
	  Value c = cast_value (fc, to, pv, arg, loc);
	  tree body = fc.pop_stmts ();
	  if (!c.ok ())
	    return error_value ();
	  append_to_statement_list (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
					    c.t), &body);
	  sw = build3 (COND_EXPR, void_type_node,
		       build2 (EQ_EXPR, boolean_type_node, sum_tag (s),
			       build_int_cst (unsigned_type_node, i)),
		       body, sw);
	}
      fc.add (sw);
      return Value (res, to);
    }
  /* The official compiler casts an instance of a generic struct whose only
     field is of the sum, which a match narrows a sum to, by its field.  */
  std::string npath;
  if (flag_v_issue_compatible && ut->kind == TK_SUM
      && unalias (v.type)->kind == TK_STRUCT && unalias (v.type)->generic_of
      && expr_path (arg, npath) && fc.find_cast (npath)
      && sum_variant_index (ut, v.type) < 0)
    {
      VType *w = unalias (v.type);
      resolve_struct (w);
      if (w->st->fields.size () == 1
	  && unalias (w->st->fields[0].type) == ut)
	{
	  complete_struct (w);
	  tree fd = w->st->fields[0].field;
	  return Value (build3 (COMPONENT_REF, TREE_TYPE (fd), v.t, fd,
				NULL_TREE), to);
	}
    }
  if (v.ok () && (ut->kind == TK_SUM || ut->kind == TK_IFACE))
    v.type = issue_arith_type (arg, v.type);
  return cast_value (fc, to, v, arg, loc);
}

/* Whether cast_value converts what an option of the type that the cast names
   holds, as of `?bool(1)`.  */

static bool casts_option_payload;

/* The conversion of V to TO, which ARG at LOC wrote.  */

static Value
cast_value (FnCtx &fc, VType *to, Value v, Expr *arg, location_t loc)
{
  VType *ut = unalias (to);
  VType *uf = unalias (v.type);
  tree gt = gcc_type (to);
  if (uf == ut)
    return Value (v.t, to);
  /* In a translated file, a cast to V's int is to C's, and one of a
     scalar to a bool is whether it is not zero.  */
  if (translated_code (fc) && c_scalar (uf)
      && (ut == bt.int_ || ut->kind == TK_BOOL))
    return c_convert (fc, v, to);
  /* As V's documentation has it, a map does not become a pointer, also in
     unsafe code, where it would be one to what the run time keeps of it; nor
     a number.  A function becomes no number by itself, and a number no bool,
     as with the official compiler.  A channel becomes one only in unsafe
     code.  */
  if (!translated_code (fc))
    {
      bool pointer = ut->kind == TK_PTR || ut->kind == TK_VOIDPTR
		     || ut->kind == TK_FN;
      if ((uf->kind == TK_MAP
	   && (pointer || ut->kind == TK_INT || ut->kind == TK_CHAN
	       || ut->kind == TK_THREAD))
	  || (uf->kind == TK_FN && ut->kind == TK_INT)
	  || ((uf->kind == TK_CHAN || uf->kind == TK_THREAD)
	      && (ut->kind == TK_FN || ut->kind == TK_MAP)))
	{
	  error_at (loc, "cannot cast %qs to %qs", v.type->name.c_str (),
		    to->name.c_str ());
	  return error_value ();
	}
      if (ut->kind == TK_BOOL && fc.unsafe_depth == 0
	  && (uf->kind == TK_INT
	      || (uf->kind == TK_INT_LIT && !casts_option_payload)))
	{
	  error_at (loc, "cannot cast to bool - use e.g. %<some_int != 0%> "
		    "instead");
	  return error_value ();
	}
      if ((uf->kind == TK_CHAN || uf->kind == TK_THREAD)
	  && ut->kind == TK_PTR && fc.unsafe_depth == 0
	  && unsafe_rule (fc, loc, Upstream::none, "cannot cast %qs to %qs "
			  "outside %<unsafe%>", v.type->name.c_str (),
			  to->name.c_str ()))
	return error_value ();
    }
  /* ?T(x) of a scalar: x cast to T, in the option, as with the official
     compiler: ?int(false) is 0.  */
  if (ut->kind == TK_OPTION && ut->elem)
    {
      VType *pe = unalias (ut->elem);
      auto scalar = [] (VType *x) {
	return x->kind == TK_INT || x->kind == TK_INT_LIT || x->kind == TK_BOOL
	       || x->kind == TK_FLOAT || x->kind == TK_FLOAT_LIT
	       || x->kind == TK_ENUM;
      };
      if (scalar (pe) && scalar (uf) && pe != uf)
	{
	  bool saved = casts_option_payload;
	  casts_option_payload = true;
	  Value c = cast_value (fc, ut->elem, v, arg, loc);
	  casts_option_payload = saved;
	  if (!c.ok ())
	    return c;
	  return wrap_option (fc, c, to, loc);
	}
    }
  switch (ut->kind)
    {
    case TK_INT:
      if (uf->kind == TK_INT || uf->kind == TK_INT_LIT || uf->kind == TK_ENUM
	  || uf->kind == TK_BOOL)
	return Value (fold_convert (gt, v.t), to);
      if ((uf->kind == TK_FLOAT || uf->kind == TK_FLOAT_LIT)
	  && TYPE_UNSIGNED (gt) && TYPE_PRECISION (gt) == 64)
	{
	  /* Like V's C backend: NaN and negative values give 0, values of
	     2^64 and more the largest u64.  */
	  tree x = fold_convert (double_type_node, v.t);
	  if (!TREE_CONSTANT (x))
	    x = save_to_tmp (fc, x);
	  REAL_VALUE_TYPE r64;
	  real_from_string (&r64, "18446744073709551616.0");
	  tree neg = fold_build1 (TRUTH_NOT_EXPR, boolean_type_node,
				  fold_build2 (GE_EXPR, boolean_type_node, x,
					       build_real (double_type_node,
							   dconst0)));
	  tree big = fold_build2 (GE_EXPR, boolean_type_node, x,
				  build_real (double_type_node, r64));
	  tree r = fold_build3 (COND_EXPR, gt, neg, build_int_cst (gt, 0),
				fold_build3 (COND_EXPR, gt, big,
					     build_all_ones_cst (gt),
					     fold_build1 (FIX_TRUNC_EXPR, gt,
							  x)));
	  return Value (r, to);
	}
      if (uf->kind == TK_FLOAT || uf->kind == TK_FLOAT_LIT)
	return Value (fold_build1 (FIX_TRUNC_EXPR, gt, v.t), to);
      if (is_ptr_like (uf))
	return Value (fold_convert (gt, v.t), to);
      break;
    case TK_FLOAT:
      /* Also a bool, as with the official compiler: 1.0 or 0.0.  */
      if (is_numeric (uf) || uf->kind == TK_BOOL)
	return Value (fold_convert (gt, v.t), to);
      break;
    case TK_ENUM:
      if (is_integer (uf) || is_float (uf))
	{
	  /* As in V, a number becomes an enum only in unsafe code (or in
	     a translated file), and a constant there should name a
	     member.  */
	  if (fc.unsafe_depth == 0 && !(fc.file && fc.file->is_translated))
	    {
	      error_at (loc, "casting numbers to enums, should be done inside "
			"%<unsafe{}%> blocks");
	      return error_value ();
	    }
	  if (fc.unsafe_depth > 0)
	    warn_invalid_enum_cast (fc, ut, arg, loc);
	  if (is_float (uf))
	    return Value (fold_build1 (FIX_TRUNC_EXPR, gt, v.t), to);
	}
      if (is_integer (uf) || uf->kind == TK_ENUM)
	return Value (fold_convert (gt, v.t), to);
      break;
    case TK_BOOL:
      if (is_integer (uf))
	return Value (fold_build2 (NE_EXPR, boolean_type_node, v.t,
				   build_zero_cst (TREE_TYPE (v.t))), to);
      break;
    case TK_VOIDPTR:
    case TK_PTR:
    case TK_FN:
      if (!conversion_ok (fc, to, v, arg, loc))
	return error_value ();
      if (is_ptr_like (uf) || is_integer (uf) || uf->kind == TK_NIL)
	return Value (fold_convert (gt, default_literal (v).t), to);
      if (uf->kind == TK_STRING && ut->kind == TK_PTR)
	return Value (fold_convert (gt, str_field (save_to_tmp (fc, v.t),
						   "str")), to);
      if (uf->kind == TK_ARRAY && ut->kind != TK_FN)
	return Value (fold_convert (gt, arr_field (save_to_tmp (fc, v.t),
						   "data")), to);
      break;
    case TK_STRUCT:
      /* As with the official V compiler, a pointer, or a struct of another
	 type, does not become a struct, also in unsafe code: *&T(p) reads
	 the struct that p points to, and T{...x} makes one of the fields of
	 another.  The code that keeps the rules of C may still do it.  */
      if ((uf->kind == TK_VOIDPTR || uf->kind == TK_PTR)
	  && !translated_code (fc))
	{
	  error_at (loc, "cannot cast %qs to struct",
		    type_name (v.type).c_str ());
	  return error_value ();
	}
      if (uf->kind == TK_STRUCT && uf != ut && !translated_code (fc)
	  && !(c_interop_code (fc) && (uf->is_c || ut->is_c)))
	{
	  error_at (loc, "cannot convert struct %qs to struct %qs",
		    type_name (v.type).c_str (), type_name (to).c_str ());
	  return error_value ();
	}
      if (uf->kind == TK_VOIDPTR || uf->kind == TK_PTR)
	/* Dereference a raw pointer as a struct value.  */
	return Value (build_simple_mem_ref (fold_convert
					    (build_pointer_type (gt), v.t)),
		      to);
      if (uf->kind == TK_STRUCT && TYPE_SIZE (gt)
	  && TYPE_SIZE (TREE_TYPE (v.t))
	  && tree_int_cst_equal (TYPE_SIZE (gt), TYPE_SIZE (TREE_TYPE (v.t))))
	return Value (fold_build1 (VIEW_CONVERT_EXPR, gt, v.t), to);
      break;
    case TK_ARRAY:
    case TK_MAP:
    case TK_STRING:
    case TK_FIXED:
      /* []Named(items) boxes each element, as with the official
	 compiler, as where a []Named is expected, also in arrays of
	 arrays.  */
      if (ut->kind == TK_ARRAY && uf->kind == TK_ARRAY
	  && array_cast_converts (v.type, to))
	return array_to_ifaces (fc, v, to, loc);
      /* As with the official compiler, the elements of arrays and maps
	 cast as they are, so only between types laid out alike: under
	 aliases, or references and voidptrs, which read as references to
	 another type only in unsafe code here.  */
      if (uf->kind == ut->kind)
	{
	  bool reads_refs = false;
	  bool alike = uf->kind == TK_STRING
		       || (uf->kind == TK_MAP
			   ? cast_elems_alike (uf->elem, ut->elem, &reads_refs)
			     && cast_elems_alike (uf->elem2, ut->elem2,
						  &reads_refs)
			   : uf->kind == TK_ARRAY && ut->kind == TK_ARRAY
			     && uf->elem
			     && unalias (uf->elem)->kind == TK_VOID
			   ? (reads_refs = true)
			   : cast_elems_alike (uf, ut, &reads_refs));
	  if (!alike)
	    {
	      error_at (loc, "cannot cast %s %qs to %qs",
			uf->kind == TK_MAP ? "map" : "array",
			v.type->name.c_str (), to->name.c_str ());
	      return error_value ();
	    }
	  if (reads_refs && fc.unsafe_depth == 0 && !v.unsafe_value
	      && !translated_code (fc)
	      && unsafe_rule (fc, loc, Upstream::none,
			      "casting %qs to %qs reads its elements as "
			      "references to another type, which is only "
			      "allowed in %<unsafe%> code",
			      v.type->name.c_str (), to->name.c_str ()))
	    return error_value ();
	  return Value (fold_build1 (VIEW_CONVERT_EXPR, gt, v.t), to);
	}
      /* [N]T(a) of an array A of T: its first N elements, and zeros past
	 its end, as with the official compiler.  */
      if (ut->kind == TK_FIXED && uf->kind == TK_ARRAY && ut->elem
	  && uf->elem && alike_under_aliases (uf->elem, ut->elem))
	{
	  Value a (save_to_tmp (fc, v.t), v.type);
	  a.lvalue = true;
	  tree res = fc.tmp (gt);
	  fc.add (build2 (MODIFY_EXPR, gt, res, build_constructor (gt, NULL)));
	  tree et = gcc_type (ut->elem);
	  for_each (fc, a, loc, [&] (Value el, tree idx, tree brk) {
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (GE_EXPR, boolean_type_node, idx,
				    isize_cst (ut->len)),
			    build1 (GOTO_EXPR, void_type_node, brk),
			    build_empty_stmt (loc)));
	    fc.add (build2 (MODIFY_EXPR, et,
			    build4 (ARRAY_REF, et, res, idx, NULL_TREE,
				    NULL_TREE),
			    fold_convert (et, el.t)));
	  });
	  return Value (res, to);
	}
      break;
    case TK_SUM:
      return to_sum (fc, v, to, loc);
    case TK_IFACE:
      {
	/* As with the official compiler, a cast makes an interface only one
	   that it embeds, but in a generic function; `as` looks at what it
	   holds.  */
	VType *fi = uf->kind == TK_PTR && uf->elem ? unalias (uf->elem) : uf;
	/* Nor is a function cast to one.  */
	if (uf->kind == TK_FN && fc.subst.empty ())
	  {
	    error_at (loc, "cannot implement interface %qs using a function",
		      to->name.c_str ());
	    return error_value ();
	  }
	if (fi->kind == TK_IFACE && fi != ut && fc.subst.empty ()
	    && !iface_embeds_p (fi, ut))
	  {
	    error_at (loc, "cannot implement interface %qs with a different "
		      "interface %qs; use %<as %s%>", to->name.c_str (),
		      fi->name.c_str (), to->name.c_str ());
	    return error_value ();
	  }
	return to_iface (fc, v, to, loc);
      }
    case TK_OPTION:
    case TK_RESULT:
      /* ?&T(o) of an option O of T: an option of a reference to a copy of
	 what O holds, or none, as with the official compiler.  */
      if (ut->kind == TK_OPTION && uf->kind == TK_OPTION && ut->elem
	  && uf->elem && unalias (ut->elem)->kind == TK_PTR
	  && unalias (ut->elem)->elem
	  && alike_under_aliases (unalias (ut->elem)->elem, uf->elem))
	{
	  tree o = save_to_tmp (fc, v.t);
	  tree res = fc.tmp (gt);
	  fc.push_stmts ();
	  Value box = heap_box (fc, Value (opt_data (o), uf->elem));
	  Value w = box.ok ()
		    ? wrap_option (fc, Value (fold_convert (gcc_type (ut->elem),
							     box.t),
					      ut->elem), to, loc)
		    : box;
	  if (w.ok ())
	    fc.add (build2 (MODIFY_EXPR, gt, res, w.t));
	  tree some = fc.pop_stmts ();
	  if (!w.ok ())
	    return error_value ();
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (EQ_EXPR, boolean_type_node, opt_state (o),
				  build_int_cst (TREE_TYPE (opt_state (o)), 0)),
			  some, build2 (MODIFY_EXPR, gt, res,
					option_none (to).t)));
	  return Value (res, to);
	}
      return convert_to (fc, v, to, loc);
    default:
      break;
    }
  return convert_to (fc, v, to, loc, "conversion");
}

/* ---------------------------------------------------------------------
   The main expression switch.  */

static Value voidptr_iface (FnCtx &fc, const Value &v, VType *iface, VType *to);

static Value
lower_prefix (FnCtx &fc, Expr *e, VType *expected)
{
  /* `&typeof(obj.$(field.name)).idx {}' in a generic function: the official
     compiler makes a default value of what the field refers to, whose braces
     the parser takes for a block.  */
  if (e->op == T_AMP && !fc.subst.empty ()
      && expected && unalias (expected)->kind == TK_PTR
      && e->a && e->a->kind == E_SELECTOR && e->a->name == "idx"
      && e->a->a && e->a->a->kind == E_TYPEOF)
    {
      VType *rt = typeof_type (fc, e->a->a->a, e->loc);
      if (rt && unalias (rt) == unalias (expected)
	  && unalias (unalias (rt)->elem)->kind == TK_STRUCT)
	{
	  Value d = default_value (fc, unalias (rt)->elem, e->loc);
	  return d.ok () ? heap_box (fc, d) : d;
	}
    }
  switch (e->op)
    {
    case T_MINUS:
      {
	Value v = lower_expr (fc, e->a, expected);
	if (!v.ok ())
	  return v;
	if (FnInfo *ov = operator_method (v.type, "-"))
	  {
	    (void) ov;
	  }
	/* In a translated file, as in C, of what C promotes first: an int
	   of a bool, and of an enum or what is narrower than an int, the
	   type that C promotes it to.  */
	if (translated_code (fc) && c_scalar (v.type)
	    && v.type->kind != TK_INT_LIT && !c_floating (v.type))
	  {
	    VType *pt = unalias (v.type)->kind == TK_BOOL ? bt.int_
			: c_promote (v.type);
	    tree x = fold_convert (gcc_type (pt), v.t);
	    return c_narrow_int (Value (fold_build1 (NEGATE_EXPR,
						     TREE_TYPE (x), x), pt));
	  }
	if (!is_numeric (v.type))
	  {
	    error_at (e->loc, "cannot negate a value of type %qs",
		      v.type->name.c_str ());
	    return error_value ();
	  }
	return Value (fold_build1 (NEGATE_EXPR, TREE_TYPE (v.t), v.t), v.type);
      }
    case T_PLUS:
      return lower_expr (fc, e->a, expected);
    case T_NOT:
      {
	Value v = lower_expr (fc, e->a, bt.bool_);
	v = convert_to (fc, v, bt.bool_, e->loc);
	if (!v.ok ())
	  return v;
	return Value (fold_build1 (TRUTH_NOT_EXPR, boolean_type_node, v.t),
		      bt.bool_);
      }
    case T_TILDE:
      {
	Value v = lower_expr (fc, e->a, expected);
	if (!v.ok ())
	  return v;
	if (translated_code (fc) && c_scalar (v.type)
	    && v.type->kind != TK_INT_LIT && !c_floating (v.type))
	  {
	    VType *pt = unalias (v.type)->kind == TK_BOOL ? bt.int_
			: c_promote (v.type);
	    tree x = fold_convert (gcc_type (pt), v.t);
	    return c_narrow_int (Value (fold_build1 (BIT_NOT_EXPR,
						     TREE_TYPE (x), x), pt));
	  }
	if (!is_integer (v.type) && unalias (v.type)->kind != TK_ENUM)
	  {
	    error_at (e->loc, "%<~%> needs an integer");
	    return error_value ();
	  }
	/* The complement of a literal is a literal, which takes the type
	   that the expression gives it: `x &= ~(1 << 2)`.  */
	if (v.type->kind == TK_INT_LIT && TREE_CODE (v.t) == INTEGER_CST)
	  {
	    widest_int w = wi::bit_not (wi::to_widest (v.t));
	    if (wi::fits_shwi_p (w))
	      return Value (wide_int_to_tree (gcc_type (bt.i64), w),
			    bt.int_lit);
	  }
	if (v.type->kind == TK_INT_LIT)
	  v = default_literal (v);
	return Value (fold_build1 (BIT_NOT_EXPR, TREE_TYPE (v.t), v.t),
		      v.type);
      }
    case T_STAR:
      {
	/* As with the official compiler, `*b?` of a reference B to an
	   option is `(*b)?`.  */
	if (e->a->kind == E_OR && e->a->or_kind != OR_BLOCK && e->a->a)
	  {
	    VType *rt0 = expr_type_quiet (fc, e->a->a);
	    VType *ru = rt0 ? unalias (rt0) : nullptr;
	    if (ru && ru->kind == TK_PTR
		&& (unalias (ru->elem)->kind == TK_OPTION
		    || unalias (ru->elem)->kind == TK_RESULT))
	      {
		Expr *d = new_expr (E_PREFIX, e->loc);
		d->op = T_STAR;
		d->a = e->a->a;
		Expr *o = new_expr (E_OR, e->a->loc);
		*o = *e->a;
		o->a = d;
		return lower_expr (fc, o, expected);
	      }
	  }
	Value v = lower_expr (fc, e->a);
	if (!v.ok ())
	  return v;
	VType *t = unalias (v.type);
	if (t->kind == TK_VOIDPTR)
	  {
	    error_at (e->loc, "cannot dereference a %<voidptr%>; cast it to "
			      "a typed reference first");
	    return error_value ();
	  }
	/* A mut parameter or receiver is the reference to the caller's
	   value that it denotes, as with the official V compiler, which a
	   `mut value T` of a generic T is also when T is a reference, and
	   in a translated file, as C's `T **p`, one of a reference too.  */
	bool c_mut_ref = false;
	if (translated_code (fc) && strip_parens (e->a)->kind == E_IDENT)
	  if (LocalVar *lv = fc.lookup_var (strip_parens (e->a)->name))
	    c_mut_ref = lv->is_mut_param;
	if ((t->kind != TK_PTR || c_mut_ref) && v.mut_ref && v.lvalue)
	  return v;
	if (v.mut_ref && v.lvalue && e->a->kind == E_IDENT)
	  if (LocalVar *lv = fc.lookup_var (e->a->name))
	    if (lv->is_generic_mut)
	      return v;
	if (t->kind != TK_PTR)
	  {
	    error_at (e->loc, "cannot dereference a value of type %qs",
		      v.type->name.c_str ());
	    return error_value ();
	  }
	if (unknown_c_layout (t->elem, e->loc))
	  return error_value ();
	Value r = deref (v);
	return apply_smartcast (fc, e, r);
      }
    case T_AMP:
      {
	Expr *x = e->a;
	while (x->kind == E_PAREN)
	  x = x->a;
	/* &C.name(p).field: the field of what the cast &C.name(p) refers
	   to, as &Name(p).field is.  */
	if (x->kind == E_SELECTOR && x->a && e->a->kind != E_PAREN)
	  {
	    Expr *root = x->a;
	    while ((root->kind == E_SELECTOR || root->kind == E_INDEX)
		   && root->a)
	      root = root->a;
	    VType *ct = nullptr;
	    if (root->kind == E_CALL && root->args.size () == 1 && root->a
		&& root->a->kind == E_SELECTOR && root->a->a
		&& root->a->a->kind == E_IDENT && root->a->a->name == "C"
		&& is_type_expr (fc, root->a, &ct) && ct
		&& unalias (ct)->kind == TK_STRUCT)
	      {
		Expr *cast = new_expr (E_PREFIX, root->loc);
		cast->op = T_AMP;
		cast->a = new_expr (E_CALL, root->loc);
		*cast->a = *root;
		/* A copy of the selectors, whose root is the cast.  */
		std::vector<Expr *> chain;
		for (Expr *y = x; y != root; y = y->a)
		  chain.push_back (y);
		Expr *at = cast;
		for (size_t i = chain.size (); i-- > 0;)
		  {
		    Expr *c = new_expr (chain[i]->kind, chain[i]->loc);
		    *c = *chain[i];
		    c->a = at;
		    at = c;
		  }
		return lower_expr (fc, at, expected);
	      }
	  }
	/* &m[k] or { ... }: the address of the value in the map, or what
	   the block gives when the key is missing, nil say, as with the
	   official compiler.  */
	if (x->kind == E_OR && x->or_kind == OR_BLOCK && x->a)
	  {
	    Expr *ix = strip_parens (x->a);
	    VType *cu = nullptr;
	    if (ix->kind == E_INDEX && ix->b && ix->b->kind != E_RANGE)
	      {
		VType *ct = expr_type_quiet (fc, ix->a);
		cu = ct && !is_error (ct) ? unalias (ct) : nullptr;
		while (cu && cu->kind == TK_PTR)
		  cu = unalias (cu->elem);
	      }
	    if (cu && cu->kind == TK_MAP)
	      {
		if (!element_address_ok (fc, ix))
		  return error_value ();
		Value m = lower_expr (fc, ix->a);
		if (!m.ok ())
		  return m;
		while (unalias (m.type)->kind == TK_PTR)
		  m = deref (m);
		Value key = lower_expr (fc, ix->b, cu->elem);
		key = map_key_value (fc, key, cu->elem, ix->b->loc);
		if (!key.ok ())
		  return key;
		tree kp = map_key_ptr (fc, key, cu->elem);
		VType *pt = ptr_to (cu->elem2);
		tree pgt = gcc_type (pt);
		tree res = fc.tmp (pgt);
		fc.add (build2 (MODIFY_EXPR, pgt, res,
				fold_convert (pgt,
					      build_call_n (rt ("__v_map_get"),
							    2, m.t, kp))));
		fc.push_stmts ();
		fc.push_scope ();
		int errors = errorcount;
		Value bv = lower_block_value (fc, x->block, pt, false);
		fc.pop_scope ();
		check_or_value (fc, x, bv, pt, false, errors);
		if (!bv.noreturn && bv.ok () && bv.type->kind != TK_VOID)
		  {
		    bv = convert_to (fc, bv, pt, x->loc);
		    if (bv.ok ())
		      fc.add (build2 (MODIFY_EXPR, pgt, res, bv.t));
		  }
		tree fail = fc.pop_stmts ();
		fc.add (build3 (COND_EXPR, void_type_node,
				build2 (EQ_EXPR, boolean_type_node, res,
					build_int_cst (pgt, 0)),
				fail, build_empty_stmt (x->loc)));
		return Value (res, pt);
	      }
	  }
	/* As with the official compiler, & of the name of a function taken
	   as a voidptr is the function, as in C, rather than the address
	   of a copy of it.  */
	if (x->kind == E_IDENT && expected
	    && unalias (expected)->kind == TK_VOIDPTR
	    && !fc.lookup_var (x->name) && fc.mod
	    && !find_global (fc.mod, x->name) && !find_const (fc.mod, x->name))
	  {
	    VType *xt = expr_type_quiet (fc, x);
	    if (xt && unalias (xt)->kind == TK_FN)
	      return lower_expr (fc, x, expected);
	  }
	/* As with the official compiler, & of a constant of a number or
	   a string is the address of the constant, the same each time,
	   which only unsafe code may write through.  */
	if (x->kind == E_IDENT && !fc.lookup_var (x->name) && fc.mod
	    && !find_global (fc.mod, x->name))
	  if (ConstInfo *c = find_const (fc.mod, x->name))
	    {
	      resolve_const (c);
	      if (!is_error (c->type) && c->folded)
		{
		  before_vinit_check_const (fc, c, x->loc);
		  static std::map<ConstInfo *, tree> storage;
		  tree &var = storage[c];
		  if (!var)
		    {
		      std::string sym = "__v_constaddr_"
					+ (c->mod->cprefix.empty ()
					   ? std::string ("")
					   : c->mod->cprefix + "__")
					+ c->decl->name;
		      if (!plain_module_p (c->mod)
			  || !plain_name_p (c->decl->name))
			sym += symbol_hash (c->mod->path + "."
					    + c->decl->name);
		      tree gt = gcc_type (c->type);
		      var = comdat_var (sym, gt);
		      DECL_INITIAL (var) = fold_convert (gt, c->folded);
		      add_global_decl (var);
		    }
		  return Value (build_fold_addr_expr (var), ptr_to (c->type));
		}
	    }
	/* &&T(x), &&&T(x)...: a cast of a pointer or an integer to a
	   reference of that depth, as with the official compiler.  */
	{
	  int depth = 1;
	  Expr *y = x;
	  while (y->kind == E_PREFIX && y->op == T_AMP && y->a)
	    {
	      depth++;
	      y = y->a;
	    }
	  VType *t = nullptr;
	  if (depth > 1 && y->kind == E_CALL && y->args.size () == 1 && y->a
	      && is_type_expr (fc, y->a, &t) && t
	      && unalias (t)->kind != TK_SUM && unalias (t)->kind != TK_IFACE)
	    {
	      Value v = lower_expr (fc, y->args[0]);
	      if (!v.ok ())
		return v;
	      v = array_cast_source (fc, ptr_to (t), v, y->args[0]);
	      /* The official compiler takes a fixed array for the address
		 of its elements there, which V's documentation does
		 not.  */
	      if (flag_v_issue_compatible && fc.unsafe_depth > 0
		  && unalias (v.type)->kind == TK_FIXED)
		v = Value (heap_box (fc, v).t, ptr_to (unalias (v.type)->elem));
	      if (is_ptr_like (v.type) || is_integer (v.type)
		  || v.type->kind == TK_NIL)
		{
		  VType *pe = t;
		  for (int i = 1; i < depth; i++)
		    pe = ptr_to (pe);
		  if (!pointer_cast_ok (fc, pe, v, y->args[0], e->loc))
		    return error_value ();
		  VType *pt = ptr_to (pe);
		  return Value (fold_convert (gcc_type (pt),
					      default_literal (v).t), pt);
		}
	    }
	}
	/* &Type(expr): a pointer cast.  */
	if (x->kind == E_CALL && x->args.size () == 1 && x->a)
	  {
	    VType *t = nullptr;
	    /* &Type[T](expr): the type arguments, which the call has.  */
	    if (!x->targs.empty () && x->a->targs.empty ()
		&& (x->a->kind == E_IDENT || x->a->kind == E_SELECTOR))
	      x->a->targs = x->targs;
	    /* &Iface(nil) and &Sum(nil) are null references, as with the
	       official V compiler, rather than references to empty
	       values.  */
	    Expr *arg = x->args[0];
	    while (arg->kind == E_PAREN
		   || (arg->kind == E_UNSAFE && arg->block
		       && arg->block->stmts.size () == 1
		       && arg->block->stmts[0]->kind == S_EXPR))
	      arg = arg->kind == E_PAREN ? arg->a
		    : arg->block->stmts[0]->expr;
	    if (arg->kind == E_NIL && is_type_expr (fc, x->a, &t) && t
		&& (unalias (t)->kind == TK_SUM
		    || unalias (t)->kind == TK_IFACE))
	      {
		if (strip_parens (x->args[0])->kind == E_NIL
		    && !null_allowed (fc, arg) && !fc.discard
		    && !translated_code (fc)
		    && unsafe_rule (fc, arg->loc, Upstream::none,
				    "%<nil%> is only allowed in %<unsafe%> "
				    "code"))
		  return error_value ();
		return Value (null_pointer_node, ptr_to (t));
	      }
	    if (flag_v_issue_compatible && is_type_expr (fc, x->a, &t) && t
		&& unalias (t)->kind == TK_IFACE)
	      {
		VType *at = expr_type_quiet (fc, x->args[0]);
		if (at && unalias (at)->kind == TK_VOIDPTR)
		  {
		    Value v = lower_expr (fc, x->args[0]);
		    return v.ok () ? voidptr_iface (fc, v, t, ptr_to (t)) : v;
		  }
	      }
	    /* &Sum(p) of a voidptr P refers to the sum that P points at, as
	       with the official compiler: a conversion of the pointer.  */
	    if (is_type_expr (fc, x->a, &t) && t
		&& unalias (t)->kind == TK_SUM)
	      {
		VType *at = expr_type_quiet (fc, x->args[0]);
		if (at && unalias (at)->kind == TK_VOIDPTR
		    && sum_variant_index (unalias (t), at) < 0)
		  {
		    Value v = lower_expr (fc, x->args[0]);
		    if (!v.ok ())
		      return v;
		    if (fc.unsafe_depth == 0 && !v.unsafe_value
			&& !translated_code (fc))
		      {
			error_at (e->loc, "cannot cast %<voidptr%> to %qs outside "
				  "%<unsafe%>", ptr_to (t)->name.c_str ());
			return error_value ();
		      }
		    return Value (fold_convert (gcc_type (ptr_to (t)), v.t),
				  ptr_to (t));
		  }
	      }
	    if (is_type_expr (fc, x->a, &t) && t
		&& unalias (t)->kind != TK_SUM && unalias (t)->kind != TK_IFACE)
	      {
		Value v = lower_expr (fc, array_header_cast_arg (e)
					  ? strip_parens (x->args[0])
					  : x->args[0]);
		if (!v.ok ())
		  return v;
		VType *pt = ptr_to (t);
		/* And so does &T(p) of a reference P to an interface value,
		   which refers to what the interface holds.  */
		if (unalias (v.type)->kind == TK_PTR && unalias (v.type)->elem
		    && unalias (unalias (v.type)->elem)->kind == TK_IFACE
		    && unalias (t)->kind != TK_IFACE)
		  {
		    /* But as a C struct, whose name may be the one that the
		       official compiler gives the interface in C, it refers
		       to the interface value itself.  */
		    if (unalias (t)->is_c)
		      {
			if (!pointer_cast_ok (fc, t, v, x->args[0], e->loc))
			  return error_value ();
			return Value (fold_convert (gcc_type (pt), v.t), pt);
		      }
		    v = deref (v);
		  }
		/* &T(i) of an interface value reads what it holds as a T, as
		   with the official compiler, which takes it outside unsafe
		   code too, whatever the interface holds.  */
		if (unalias (v.type)->kind == TK_IFACE)
		  {
		    if (fc.unsafe_depth == 0 && !v.unsafe_value
			&& !translated_code (fc) && !fc.discard
			&& unsafe_rule (fc, e->loc, Upstream::none,
					"reading the interface value as a "
					"%qs, which it may not hold, is only "
					"allowed in %<unsafe%> code",
					t->name.c_str ()))
		      return error_value ();
		    tree o = save_to_tmp (fc, v.t);
		    return Value (fold_convert (gcc_type (pt),
						component (o, "_object")), pt);
		  }
		/* &T(x) of an interface value that a smart cast narrows to T
		   refers to what it holds.  */
		if (v.lvalue && v.mut_ref && unalias (v.type) == unalias (t))
		  return Value (fold_convert (gcc_type (pt), addr_of (fc, v)), pt);
		/* `&[]u8(a)` of an array A that is a place, also through an
		   alias, refers to it, as V's documentation has it; another
		   array, as the value of an if or a match, and `&Alias(a)`,
		   are copied, as with the official compiler, also outside
		   unsafe code.  */
		VType *avu = unalias (v.type);
		if (avu->kind == TK_ARRAY && unalias (t)->kind == TK_ARRAY
		    && avu->elem && unalias (t)->elem
		    && unalias (avu->elem) == unalias (unalias (t)->elem))
		  {
		    if (array_header_cast_arg (e) && v.lvalue)
		      return Value (fold_convert (gcc_type (pt),
						  addr_of (fc, v)), pt);
		    Value c = convert_to (fc, v, t, x->loc);
		    if (!c.ok ())
		      return c;
		    return heap_box (fc, c);
		  }
		/* `&SS('hi')` of a string under an alias of string: a copy on
		   the heap, as with the official compiler.  */
		if (avu->kind == TK_STRING && unalias (t) == avu)
		  return heap_box (fc, Value (v.t, t));
		if (!pointer_cast_ok (fc, t, v, x->args[0], e->loc))
		  return error_value ();
		/* &Variant(p) of a reference P to a sum refers to the value of
		   that variant that the sum holds, as with the official
		   compiler.  */
		VType *vu = unalias (v.type);
		if (vu->kind == TK_PTR && vu->elem
		    && unalias (vu->elem)->kind == TK_SUM)
		  {
		    VType *su = unalias (vu->elem);
		    int idx = sum_variant_index (su, t);
		    tree pl = idx >= 0
			      ? sum_payload (build_simple_mem_ref (v.t), su, idx)
			      : NULL_TREE;
		    if (pl)
		      return Value (fold_convert (gcc_type (pt),
						  build_fold_addr_expr (pl)),
				    pt);
		  }
		v = array_cast_source (fc, t, v, x->args[0]);
		if (is_ptr_like (v.type) || is_integer (v.type)
		    || v.type->kind == TK_NIL)
		  return Value (fold_convert (gcc_type (pt),
					      default_literal (v).t), pt);
		/* &T(value): heap copy of a converted value.  */
		Value c = lower_cast (fc, t, x->args[0], x->loc);
		if (!c.ok ())
		  return c;
		return heap_box (fc, c);
	      }
	  }
	/* &int{x} of a scalar type: a heap copy of X, as with the official
	   compiler.  */
	if (x->kind == E_STRUCT_INIT && x->type && x->type->kind == TR_NAME
	    && x->type->mod.empty () && x->type->args.empty ())
	  {
	    VType *st = fc.resolve (x->type);
	    VType *su = st && !is_error (st) ? unalias (st) : nullptr;
	    if (su && (is_numeric (su) || su->kind == TK_BOOL))
	      {
		if (x->args.size () != 1 || !x->positional)
		  {
		    error_at (x->loc, "%<&%s{...}%> takes one value",
			      st->name.c_str ());
		    return error_value ();
		  }
		Value v = lower_expr (fc, x->args[0], st);
		v = convert_to (fc, v, st, x->args[0]->loc, "value");
		if (!v.ok ())
		  return v;
		return heap_box (fc, v);
	      }
	  }
	/* &Struct{...}: heap allocation, as of the other values that the
	   official compiler takes the address of: arrays, maps, what an if
	   gives, what `?` and `!` give, and an or-block that exits, which
	   is what the option holds, conversions to sums and interfaces,
	   and, as V's documentation has it, what `as` makes of a sum that is
	   no place, as `&(f() as T)`, whose storage the reference keeps.  */
	bool heap_value = x->kind == E_STRUCT_INIT || x->kind == E_ARRAY_LIT
			  || x->kind == E_MAP_LIT || x->kind == E_ARRAY_INIT
			  || x->kind == E_IF
			  || (x->kind == E_OR
			      && (x->or_kind != OR_BLOCK || block_exits (x->block)))
			  || (x->kind == E_CALL && !value_operand_p (fc, x, true))
			  || (x->kind == E_AS && value_operand_p (fc, x));
	/* &((Conv(x) as [N]T)[i]), as with the official compiler: the
	   element of a copy on the heap of what `as` makes of the sum.  */
	if (x->kind == E_INDEX && x->b && x->b->kind != E_RANGE)
	  {
	    Expr *pa = strip_parens (x->a);
	    Expr *op = pa->kind == E_AS && pa->a ? strip_parens (pa->a) : nullptr;
	    VType *ct = nullptr;
	    if (op && op->kind == E_CALL && op->a && is_type_expr (fc, op->a, &ct)
		&& ct)
	      {
		Value pv = lower_expr (fc, pa);
		if (!pv.ok ())
		  return pv;
		VType *fu = unalias (pv.type);
		if (fu->kind == TK_FIXED)
		  {
		    tree p = save_to_tmp (fc, heap_box (fc, pv).t);
		    Value iv = index_value (fc, lower_expr (fc, x->b, bt.int_),
					    x->b->loc);
		    if (!iv.ok ())
		      return iv;
		    tree i = save_to_tmp (fc, fold_convert (v_int_type (), iv.t));
		    if (flag_bounds_check)
		      fc.add (bounds_check (i, isize_cst (fu->len), x->loc));
		    tree el = build4 (ARRAY_REF, gcc_type (fu->elem),
				      build_simple_mem_ref (p), i, NULL_TREE,
				      NULL_TREE);
		    return Value (build_fold_addr_expr (el), ptr_to (fu->elem));
		  }
	      }
	  }
	/* As with the official compiler, no address of other values, nor of
	   their fields or elements, which have no place of their own.  */
	if (!heap_value
	    && (value_operand_p (fc, x, true) || unaddressable_p (fc, x)))
	  {
	    error_at (e->loc, "cannot take the address of %qs",
		      expr_to_string (x).c_str ());
	    return error_value ();
	  }
	if (heap_value)
	  {
	    VType *exp = expected && unalias (expected)->kind == TK_PTR
			 ? unalias (expected)->elem : nullptr;
	    Value v = lower_expr (fc, x, exp);
	    if (!v.ok ())
	      return v;
	    v = default_literal (v);
	    return heap_box (fc, v);
	  }
	if (!call_borrowed_addr_p (e) && !fixed_array_ref_ok (fc, x))
	  return error_value ();
	/* `&s[i]`: the address of a byte of a string, to read it through, as
	   with the official compiler.  */
	bool string_byte = false;
	if (x->kind == E_INDEX && x->b && x->b->kind != E_RANGE)
	  {
	    VType *st = expr_static_type (fc, strip_parens (x->a));
	    string_byte = st && unalias (st)->kind == TK_STRING;
	  }
	bool saved_lfr = fc.lvalue_for_read, saved_up = fc.unlocked_place;
	if (string_byte)
	  fc.lvalue_for_read = true;
	fc.unlocked_place = unlocked_place_p (fc, x);
	Value v = lower_lvalue (fc, x);
	fc.lvalue_for_read = saved_lfr;
	fc.unlocked_place = saved_up;
	if (!v.ok ())
	  return v;
	if (string_byte)
	  v.is_mut = false;
	if (!element_address_ok (fc, x))
	  return error_value ();
	/* What a reference to the payload of a sum type points to would
	   change type with a variant assigned to the sum, which the official
	   V compiler leaves to the programmer.  */
	if (v.sum_payload && fc.unsafe_depth == 0 && !fc.discard
	    && !translated_code (fc)
	    && unsafe_rule (fc, e->loc, Upstream::none,
			    "cannot take the address of the payload of a "
			    "mutable sum type outside %<unsafe%>, as a "
			    "variant assigned to the sum would replace it"))
	  return error_value ();
	if (!flag_v_issue_compatible && fc.unsafe_depth == 0 && !fc.discard)
	  {
	    if (unaligned_place_p (v.t)
		&& unsafe_rule (fc, e->loc, Upstream::none, "cannot take the "
				"address of %qs outside %<unsafe%>, as it is "
				"not aligned in its packed struct",
				expr_to_string (x).c_str ()))
	      return error_value ();
	    /* Of what an immutable place holds, which another reference to
	       it may still replace, it is that of a copy.  */
	    tree vb = v.held_in ? get_base_address (v.t) : NULL_TREE;
	    if (v.held_in && !(vb && DECL_P (vb)))
	      return heap_box (fc, v);
	  }
	if (x->kind == E_IDENT)
	  {
	    LocalVar *lv = fc.lookup_var (x->name);
	    /* Already heap or caller storage, unless a smart cast narrows
	       it to what it holds.  */
	    if (lv && lv->is_ref && !lv->is_shared && !lv->opt_ref && v.ok ()
		&& unalias (v.type) == unalias (lv->type))
	      return Value (lv->decl, ptr_to (lv->type));
	  }
	/* The option of the caller, or a copy of the one that a value was
	   passed as.  */
	if (v.mut_opt)
	  {
	    tree ht = build_pointer_type (gcc_type (v.type));
	    tree h = fc.tmp (ht);
	    fc.add (build2 (MODIFY_EXPR, ht, h,
			    fold_convert (ht, mut_opt_field (v.mut_opt,
							     "home"))));
	    fc.push_stmts ();
	    tree box = heap_box (fc, v).t;
	    fc.add (build2 (MODIFY_EXPR, ht, h, fold_convert (ht, box)));
	    tree copy = fc.pop_stmts ();
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (EQ_EXPR, boolean_type_node, h,
				    build_zero_cst (ht)), copy,
			    build_empty_stmt (e->loc)));
	    return Value (h, ptr_to (v.type));
	  }
	if (!v.lvalue)
	  {
	    v = default_literal (v);
	    return heap_box (fc, v);
	  }
	/* The official compiler gives a constant or a global whose
	   initializer is the address of a part of one of its locals
	   storage of its own, a copy of that part.  */
	if (flag_v_issue_compatible && fc.in_init && e == fc.init_tail
	    && x->kind != E_IDENT)
	  {
	    Expr *root = x;
	    while (root && (root->kind == E_INDEX || root->kind == E_SELECTOR
			    || root->kind == E_PAREN))
	      root = root->a;
	    LocalVar *lv = root && root->kind == E_IDENT
			   ? fc.lookup_var (root->name) : nullptr;
	    tree base = v.t;
	    while (handled_component_p (base))
	      base = TREE_OPERAND (base, 0);
	    if (lv && (base == lv->decl
		       || ((TREE_CODE (base) == MEM_REF
			    || INDIRECT_REF_P (base))
			   && lv->is_ref
			   && tree_strip_nop_conversions
				(TREE_OPERAND (base, 0)) == lv->decl)))
	      return heap_box (fc, v);
	  }
	VType *pt = ptr_to (v.type);
	Value r (addr_of (fc, v), pt);
	r.t = fold_convert (gcc_type (pt), r.t);
	return r;
      }
    case T_ARROW:
      {
	/* Channel receive.  */
	Value ch = lower_expr (fc, e->a);
	if (!ch.ok ())
	  return ch;
	VType *ct = unalias (ch.type);
	if (ct->kind != TK_CHAN)
	  {
	    error_at (e->loc, "cannot receive from a value of type %qs",
		      ch.type->name.c_str ());
	    return error_value ();
	  }
	tree out = fc.tmp_for (ct->elem);
	Value z = zero_val (ct->elem);
	if (z.ok () && z.t)
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (out), out, z.t));
	v_mark_addressable (out);
	tree pop = build_call_n (rt ("__v_chan_pop"), 2, ch.t,
				 build_fold_addr_expr (out));
	/* A closed channel gives the zero value, as with the official
	   compiler, but in safe code none that is null.  */
	std::string null_field;
	if (!flag_v_issue_compatible && fc.unsafe_depth == 0
	    && null_in_zero (ct->elem, &null_field, true))
	  pop = build3 (COND_EXPR, void_type_node,
			build2 (NE_EXPR, boolean_type_node, pop,
				integer_zero_node),
			build_call_n (rt ("__v_chan_closed_ref"), 0),
			build_empty_stmt (e->loc));
	fc.add (pop);
	return Value (out, ct->elem);
      }
    default:
      break;
    }
  error_at (e->loc, "unsupported prefix operator %qs", tok_kind_name (e->op));
  return error_value ();
}

/* What an assignment or an increment of LHS, whose place is LV, changes:
   for the reference of `for mut x in &coll`, the element it refers to,
   unless the value assigned, of type RHS, is a reference itself.  */

Value
auto_deref_target (FnCtx &fc, Expr *lhs, Value lv, VType *rhs)
{
  /* `*v = 2` of a `mut value T` whose T is a reference to an int assigns
     what the reference refers to, as with the official compiler.  */
  if (rhs && lv.ok () && lhs->kind == E_PREFIX && lhs->op == T_STAR
      && lhs->a->kind == E_IDENT && unalias (lv.type)->kind == TK_PTR)
    if (LocalVar *gv = fc.lookup_var (lhs->a->name))
      {
	VType *ur = unalias (rhs);
	if (gv->is_generic_mut && ur->kind != TK_PTR && ur->kind != TK_NIL
	    && ur->kind != TK_VOIDPTR)
	  {
	    Value d = deref (lv);
	    d.is_mut = true;
	    return d;
	  }
      }
  if (!lv.ok () || lhs->kind != E_IDENT || unalias (lv.type)->kind != TK_PTR)
    return lv;
  LocalVar *v = fc.lookup_var (lhs->name);
  if (!v || !v->auto_deref
      || (rhs && (unalias (rhs)->kind == TK_PTR
		  || unalias (rhs)->kind == TK_NIL)))
    return lv;
  Value d = deref (lv);
  d.lvalue = true;
  d.is_mut = true;
  return d;
}

/* Whether E names a `mut p &N` parameter of an integer N, which, as with
   the official compiler, ++, --, += and -= change the integer of.  */

bool
mut_ref_number_param (FnCtx &fc, Expr *e)
{
  e = strip_parens (e);
  if (e->kind != E_IDENT)
    return false;
  LocalVar *lv = fc.lookup_var (e->name);
  if (!lv || !lv->is_mut_param || !lv->is_ref || !lv->type)
    return false;
  VType *u = unalias (lv->type);
  return u->kind == TK_PTR && u->elem && is_integer (unalias (u->elem));
}

static Value
lower_postfix (FnCtx &fc, Expr *e)
{
  Value v = auto_deref_target (fc, e->a, lower_lvalue (fc, e->a), nullptr);
  if (!v.ok ())
    return v;
  if (mut_ref_number_param (fc, e->a))
    v = deref (v);
  check_alias_write (fc, e->a, true);
  if (!v.lvalue)
    {
      error_at (e->loc, "%qs needs a variable", tok_kind_name (e->op));
      return error_value ();
    }
  if (!writable_ok (fc, v, e->a, e->loc, e->op))
    return error_value ();
  VType *t = unalias (v.type);
  if (t->is_char && !translated_code (fc))
    {
      error_at (e->loc, "%qs needs a number, not %qs",
		tok_kind_name (e->op), v.type->name.c_str ());
      return error_value ();
    }
  tree gt = TREE_TYPE (v.t);
  bool atomic = atomic_ref_p (v.t);
  tree addr = save_to_tmp (fc, addr_of (fc, v));
  tree ref = build_simple_mem_ref (addr);
  tree one;
  tree_code code = e->op == T_INC ? PLUS_EXPR : MINUS_EXPR;
  if (atomic && (is_numeric (t) || t->kind == TK_PTR
		 || t->kind == TK_VOIDPTR))
    {
      Value step = is_numeric (t) ? Value (build_one_cst (gt), v.type)
		   : Value (build_one_cst (gcc_type (bt.int_)), bt.int_);
      return atomic_update (fc, addr, v.type,
			    e->op == T_INC ? T_PLUS : T_MINUS, step, e->loc);
    }
  if (t->kind == TK_PTR || t->kind == TK_VOIDPTR)
    {
      /* Pointer arithmetic, which the official compiler warns about
	 outside unsafe code.  */
      if (fc.unsafe_depth == 0 && !fc.discard && !translated_code (fc)
	  && unsafe_rule (fc, e->loc, unless_generic (fc, Upstream::warning),
			  "pointer arithmetic is only allowed in %<unsafe%> "
			  "blocks"))
	return error_value ();
      tree esz = t->kind == TK_PTR && gcc_type (t->elem) != void_type_node
		 ? TYPE_SIZE_UNIT (gcc_type (t->elem)) : size_one_node;
      tree off = e->op == T_INC ? esz : fold_build1 (NEGATE_EXPR, sizetype,
						     esz);
      tree old = save_to_tmp (fc, ref);
      fc.add (build2 (MODIFY_EXPR, gt, ref,
		      fold_build_pointer_plus (ref, off)));
      return Value (old, v.type);
    }
  /* In a translated file, a bool or an enum steps as the number that C
   promotes it to, which converts back: a bool is true unless that is
   zero.  */
  if (translated_code (fc) && (t->kind == TK_BOOL || t->kind == TK_ENUM))
    {
      tree old = save_to_tmp (fc, ref);
      VType *pt = c_promote (v.type);
      tree pgt = gcc_type (pt);
      tree n = fold_build2 (code, pgt, fold_convert (pgt, old),
			    build_one_cst (pgt));
      Value nv = c_convert (fc, Value (n, pt), v.type);
      fc.add (build2 (MODIFY_EXPR, gt, ref, fold_convert (gt, nv.t)));
      return Value (old, v.type);
    }
  if (!is_numeric (t))
    {
      error_at (e->loc, "%qs needs a number", tok_kind_name (e->op));
      return error_value ();
    }
  one = build_one_cst (gt);
  tree old = save_to_tmp (fc, ref);
  fc.add (build2 (MODIFY_EXPR, gt, ref, build2 (code, gt, ref, one)));
  return Value (old, v.type);
}

static Value
lower_is (FnCtx &fc, Expr *e)
{
  Value v = lower_expr (fc, e->a);
  if (!v.ok ())
    return v;
  /* A value that a smart cast narrows to the type tested, or to one that
     is neither a sum nor an interface, is tested again as it is
     declared, as with the official compiler, as after an assert; so is a
     sum narrowed to a variant that is a reference to a sum (see
     lower_as).  */
  std::string ipath;
  const SmartCast *isc;
  if (e->type && expr_path (e->a, ipath) && (isc = fc.find_cast (ipath)))
    {
      VType *nu = unalias (v.type);
      while (nu->kind == TK_PTR)
	nu = unalias (nu->elem);
      VType *t = nu->kind == TK_SUM || nu->kind == TK_IFACE
		 ? fc.resolve (e->type) : nullptr;
      if ((nu->kind != TK_SUM && nu->kind != TK_IFACE
	   && nu->kind != TK_OPTION)
	  || (t && !is_error (t) && unalias (t) == nu)
	  || (unalias (v.type)->kind == TK_PTR && nu->kind == TK_SUM
	      && isc->from && unalias (isc->from)->kind == TK_SUM))
	{
	  std::string saved = fc.uncast_path;
	  fc.uncast_path = ipath;
	  v = lower_expr (fc, e->a);
	  fc.uncast_path = saved;
	  if (!v.ok ())
	    return v;
	}
    }
  bool through_ref = unalias (v.type)->kind == TK_PTR;
  while (unalias (v.type)->kind == TK_PTR
	 && (pointee_kind (v.type) == TK_SUM
	     || pointee_kind (v.type) == TK_IFACE))
    v = deref (v);
  VType *vt = unalias (v.type);
  if (vt->kind == TK_SUM)
    {
      int idx = -1;
      if (!e->name.empty ())
	{
	  for (size_t i = 0; i < sum_variant_names (vt).size (); i++)
	    if (sum_variant_names (vt)[i] == e->name)
	      idx = (int) i;
	}
      else if (e->type && e->type->kind == TR_NAME
	       && (e->type->mod.empty ()
		   || lookup_type_name ("", e->type->mod, fc.tctx (), e->loc,
					true) == vt))
	{
	  for (size_t i = 0; i < sum_variant_names (vt).size (); i++)
	    if (sum_variant_names (vt)[i] == e->type->name)
	      idx = (int) i;
	}
      if (idx < 0)
	{
	  VType *t = fc.resolve (e->type);
	  if (is_error (t))
	    return error_value ();
	  idx = sum_variant_index (vt, t);
	  /* `r is &V` for a reference R to a sum with the variant V, as
	     with the official compiler.  */
	  if (idx < 0 && through_ref && unalias (t)->kind == TK_PTR)
	    idx = sum_variant_index (vt, unalias (t)->elem);
	  /* A variant of a variant that is a sum itself.  */
	  VariantPath np;
	  if (idx < 0 && nested_variant_path (vt, t, np))
	    {
	      tree s = v.lvalue ? v.t : save_to_tmp (fc, v.t);
	      tree c = nested_variant_test (s, np);
	      if (e->flag)
		c = build1 (TRUTH_NOT_EXPR, boolean_type_node, c);
	      return Value (c, bt.bool_);
	    }
	  if (idx < 0)
	    {
	      error_at (e->loc, "%qs is not a variant of %qs",
			t->name.c_str (), v.type->name.c_str ());
	      return error_value ();
	    }
	}
      tree s = v.lvalue ? v.t : save_to_tmp (fc, v.t);
      tree r = build2 (e->flag ? NE_EXPR : EQ_EXPR, boolean_type_node,
		       sum_tag (s), build_int_cst (unsigned_type_node, idx));
      return Value (r, bt.bool_);
    }
  if (vt->kind == TK_IFACE)
    {
      VType *t = fc.resolve (e->type);
      if (is_error (t))
	return error_value ();
      int sidx = -1;
      Value sum = narrowed_sum (fc, e->a, t, &sidx);
      if (sum.ok ())
	{
	  tree s = sum.lvalue ? sum.t : save_to_tmp (fc, sum.t);
	  return Value (build2 (e->flag ? NE_EXPR : EQ_EXPR, boolean_type_node,
				sum_tag (s),
				build_int_cst (unsigned_type_node, sidx)),
			bt.bool_);
	}
      /* `err is none`: whether the error is the one that none stands for,
	 or no value at all, as with the official compiler.  */
      bool is_none = unalias (t)->kind == TK_NONE;
      if (is_none && comp.builtin && comp.builtin->types.count ("None__"))
	t = comp.builtin->types["None__"];
      tree o = v.lvalue ? v.t : save_to_tmp (fc, v.t);
      tree r;
      if (unalias (t)->kind == TK_IFACE)
	r = iface_holds_iface (o, vt, t);
      else
	{
	  VType *ct = unalias (t)->kind == TK_PTR ? t->elem : t;
	  /* As with the official compiler, only a type that implements the
	     interface may be what it holds.  */
	  std::string why;
	  if (!is_none && !type_implements (ct, vt, &why))
	    {
	      error_at (e->loc, "%qs does not implement interface %qs: %s",
			t->name.c_str (), v.type->name.c_str (), why.c_str ());
	      return error_value ();
	    }
	  tree itab = fold_convert (build_pointer_type (ptr_type_node),
				    component (o, "_itab"));
	  tree ti = build_simple_mem_ref (itab);
	  r = iface_holds_type (ti, ct);
	  tree nil = build2 (EQ_EXPR, boolean_type_node,
			     fold_convert (ptr_type_node,
					   component (o, "_itab")),
			     null_pointer_node);
	  r = is_none ? build2 (TRUTH_ORIF_EXPR, boolean_type_node, nil, r)
		      : build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
				build1 (TRUTH_NOT_EXPR, boolean_type_node,
					nil), r);
	}
      if (e->flag)
	r = build1 (TRUTH_NOT_EXPR, boolean_type_node, r);
      return Value (r, bt.bool_);
    }
  if (vt->kind == TK_OPTION || vt->kind == TK_NONE)
    {
      /* x is none */
      tree o = save_to_tmp (fc, v.t);
      tree r = build2 (e->flag ? EQ_EXPR : NE_EXPR, boolean_type_node,
		       opt_state (o), build_int_cst (unsigned_char_type_node,
						     0));
      return Value (r, bt.bool_);
    }
  /* Static types: the answer is known now.  */
  VType *t = fc.resolve (e->type);
  if (is_error (t))
    return error_value ();
  bool same_t = unalias (t) == vt;
  if (t->name.size () > 1 && t->name[0] == '$')
    same_t = false;
  return Value (build_bool (e->flag ? !same_t : same_t), bt.bool_);
}

static Value
lower_as (FnCtx &fc, Expr *e)
{
  /* The official compiler has `x? as T` of a ?T that is none give a zero
     value, where `x?` alone propagates none.  */
  Expr *ox = strip_parens (e->a);
  if (flag_v_issue_compatible && ox->kind == E_OR
      && ox->or_kind == OR_PROPAGATE_OPT && e->type)
    {
      VType *tt = fc.resolve (e->type), *ot = expr_type_quiet (fc, ox->a);
      if (ot && tt && unalias (ot)->kind == TK_OPTION
	  && unalias (unalias (ot)->elem) == unalias (tt))
	{
	  Value o = lower_expr (fc, ox->a);
	  if (!o.ok ())
	    return o;
	  tree s = save_to_tmp (fc, o.t), r = fc.tmp (gcc_type (tt));
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (EQ_EXPR, boolean_type_node, opt_state (s),
				  build_zero_cst (unsigned_char_type_node)),
			  build2 (MODIFY_EXPR, TREE_TYPE (r), r, opt_data (s)),
			  build2 (MODIFY_EXPR, TREE_TYPE (r), r,
				  zero_val (tt).t)));
	  return Value (r, tt);
	}
    }
  Value v = lower_expr (fc, e->a);
  if (!v.ok ())
    return v;
  /* A sum narrowed to a variant that is a reference to a sum, as `x` of
     `type T = int | &T` after `x is &T`: `as` takes the sum that it is,
     as with the official compiler, rather than what the reference refers
     to.  */
  std::string apath;
  const SmartCast *asc;
  if (unalias (v.type)->kind == TK_PTR && unalias (v.type)->elem
      && unalias (unalias (v.type)->elem)->kind == TK_SUM
      && expr_path (e->a, apath) && (asc = fc.find_cast (apath))
      && asc->from && unalias (asc->from)->kind == TK_SUM)
    {
      std::string saved_uncast = fc.uncast_path;
      fc.uncast_path = apath;
      v = lower_expr (fc, e->a);
      fc.uncast_path = saved_uncast;
      if (!v.ok ())
	return v;
    }
  /* `o as Sum` and `o as Variant` of an option O of a sum or of a
     reference to one: of the sum that it holds, as with the official
     compiler; a none panics.  */
  if (unalias (v.type)->kind == TK_OPTION && unalias (v.type)->elem)
    {
      VType *pe = unalias (unalias (v.type)->elem);
      VType *inner = pe->kind == TK_PTR ? unalias (pe->elem) : pe;
      VType *tt = e->type ? fc.resolve (e->type) : nullptr;
      if (inner->kind == TK_SUM && !(tt && unalias (tt) == pe))
	{
	  tree o = v.lvalue && !TREE_SIDE_EFFECTS (v.t) ? v.t
		   : save_to_tmp (fc, v.t);
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (NE_EXPR, boolean_type_node, opt_state (o),
				  build_int_cst (unsigned_char_type_node, 0)),
			  build_panic ("an option that is none cast with "
				       "`as`", e->loc),
			  build_empty_stmt (e->loc)));
	  bool m = v.is_mut;
	  v = Value (opt_data (o), unalias (v.type)->elem);
	  v.lvalue = true;
	  v.is_mut = m;
	}
    }
  while (unalias (v.type)->kind == TK_PTR
	 && (unalias (unalias (v.type)->elem)->kind == TK_SUM
	     || unalias (unalias (v.type)->elem)->kind == TK_IFACE))
    v = deref (v);
  VType *vt = unalias (v.type);
  VType *t = nullptr;
  int idx = -1;
  if (vt->kind == TK_SUM && !e->name.empty ())
    {
      for (size_t i = 0; i < sum_variant_names (vt).size (); i++)
	if (sum_variant_names (vt)[i] == e->name)
	  idx = (int) i;
      if (idx >= 0)
	t = sum_variants (vt)[idx];
    }
  if (!t)
    t = fc.resolve (e->type);
  if (is_error (t))
    return error_value ();
  /* A sum as itself, as that which an option or a reference holds.  */
  if (vt->kind == TK_SUM && idx < 0 && unalias (t) == vt)
    {
      Value r (v.t, t);
      r.lvalue = v.lvalue;
      r.is_mut = v.is_mut;
      return r;
    }
  if (vt->kind == TK_SUM)
    {
      if (idx < 0)
	idx = sum_variant_index (vt, t);
      if (idx < 0)
	{
	  error_at (e->loc, "%qs is not a variant of %qs", t->name.c_str (),
		    v.type->name.c_str ());
	  return error_value ();
	}
      /* Evaluated once, also a place that a call gives.  */
      tree s;
      if (!v.lvalue)
	{
	  s = save_to_tmp (fc, v.t);
	  v_mark_addressable (s);
	}
      else if (TREE_SIDE_EFFECTS (v.t))
	s = build_simple_mem_ref (save_to_tmp (fc, addr_of (fc, v)));
      else
	s = v.t;
      /* Name the variant the sum holds, as V does.  */
      const std::vector<VType *> &vs = sum_variants (vt);
      tree held = build_v_string (v.type->name);
      for (size_t k = vs.size (); k-- > 0;)
	if (vs[k])
	  held = build3 (COND_EXPR, gcc_string_type (),
			 build2 (EQ_EXPR, boolean_type_node, sum_tag (s),
				 build_int_cst (unsigned_type_node, k)),
			 build_v_string (qualified_type_name (vs[k])), held);
      tree call = build_call_n (rt ("__v_panic_as"), 2, held,
				build_v_string (qualified_type_name (t)));
      SET_EXPR_LOCATION (call, e->loc);
      /* As with the official compiler, a variant that is an alias of the
	 type, or the type that the alias names, is one too, which `is`
	 and `match` tell apart.  */
      tree differs = build2 (NE_EXPR, boolean_type_node, sum_tag (s),
			     build_int_cst (unsigned_type_node, idx));
      for (size_t k = 0; k < vs.size (); k++)
	if ((int) k != idx && vs[k] && vs[idx]
	    && unalias (vs[k]) == unalias (vs[idx]))
	  differs = build2 (TRUTH_ANDIF_EXPR, boolean_type_node, differs,
			    build2 (NE_EXPR, boolean_type_node, sum_tag (s),
				    build_int_cst (unsigned_type_node, k)));
      fc.add (build3 (COND_EXPR, void_type_node, differs, call,
		      build_empty_stmt (e->loc)));
      tree p = sum_payload (s, vt, idx);
      if (!p)
	return Value (build_empty_stmt (e->loc), t);
      Value r (p, t);
      r.lvalue = true;
      r.is_mut = v.is_mut;
      r.sum_payload = v.is_mut && v.lvalue;
      if (v.lvalue)
	r.held_in = tree_cons (build_int_cst (unsigned_type_node, idx),
			       sum_tag (s), v.held_in);
      return r;
    }
  if (vt->kind == TK_IFACE)
    {
      tree o = v.lvalue ? v.t : save_to_tmp (fc, v.t);
      if (unalias (t)->kind == TK_IFACE)
	return to_iface (fc, Value (o, v.type), t, e->loc);
      /* `i as &Other`: a reference to the value of the other interface,
	 as with the official compiler.  */
      if (unalias (t)->kind == TK_PTR
	  && unalias (unalias (t)->elem)->kind == TK_IFACE)
	{
	  Value c = to_iface (fc, Value (o, v.type), unalias (t)->elem,
			      e->loc);
	  if (!c.ok ())
	    return c;
	  return Value (fold_convert (gcc_type (t), heap_box (fc, c).t), t);
	}
      VType *ct = unalias (t)->kind == TK_PTR ? t->elem : t;
      tree itab = fold_convert (build_pointer_type (ptr_type_node),
				component (o, "_itab"));
      tree ti = build_simple_mem_ref (itab);
      /* Name the type that the interface holds, as V does.  */
      tree call = build_call_n (rt ("__v_panic_as_iface"), 2,
				fold_convert (ptr_type_node,
					      component (o, "_itab")),
				build_v_string (qualified_type_name (ct)));
      SET_EXPR_LOCATION (call, e->loc);
      tree differs = build1 (TRUTH_NOT_EXPR, boolean_type_node,
			     iface_holds_type (ti, ct));
      fc.add (build3 (COND_EXPR, void_type_node, differs, call,
		      build_empty_stmt (e->loc)));
      SmartCast c;
      c.from = v.type;
      c.to = t;
      /* Not what `as' takes out, unlike what a condition does.  */
      Value r = smartcast_value (fc, Value (o, v.type), c);
      r.held_itab = NULL_TREE;
      return r;
    }
  /* `opt as T` of an option of T: its value, as with the official
     compiler, which reads the zero value of a none; where that would be a
     null reference, a none panics.  */
  if (vt->kind == TK_OPTION && vt->elem
      && unalias (vt->elem) == unalias (t))
    {
      tree o = save_to_tmp (fc, v.t);
      tree res = fc.tmp_for (t);
      std::string fld;
      const char *kind;
      VType *ue = unalias (t);
      tree none_v;
      if (null_zero_kind (ue)
	  || zero_struct_null_field (ue, &fld, &kind, true))
	{
	  none_v = build_panic ("an option that is none cast with `as`",
				e->loc);
	}
      else
	{
	  Value z = zero_val (t);
	  none_v = build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			   fold_convert (TREE_TYPE (res), z.t));
	}
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (EQ_EXPR, boolean_type_node, opt_state (o),
			      build_int_cst (unsigned_char_type_node, 0)),
		      build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			      fold_convert (TREE_TYPE (res), opt_data (o))),
		      none_v));
      return Value (res, t);
    }
  /* Plain conversion.  */
  return convert_to (fc, v, t, e->loc, "`as` cast");
}

/* The type of the field that the variable of `$for field in T.fields`
   stands for where it is the operand of typeof, sizeof or isreftype, as
   with the official compiler, or null.  */

static VType *
reflected_field_operand (FnCtx &fc, Expr *e)
{
  std::string n;
  if (e->a && strip_parens (e->a)->kind == E_IDENT)
    n = strip_parens (e->a)->name;
  else if (!e->a && e->type && e->type->kind == TR_NAME
	   && e->type->mod.empty () && e->type->args.empty ())
    n = e->type->name;
  else
    return nullptr;
  auto it = fc.ct.find (n);
  if (it == fc.ct.end () || it->second.kind != "field")
    return nullptr;
  return it->second.type;
}

static Value
lower_typeof (FnCtx &fc, Expr *e)
{
  /* In a match branch of several variants, the name of the variant that
     the subject holds, as with the official compiler.  */
  std::string vpath;
  if (!e->type && e->a && expr_path (e->a, vpath))
    if (const std::vector<int> *vset = fc.find_variant_set (vpath))
      {
	fc.push_stmts ();
	Value v = lower_expr (fc, e->a);
	tree pre = fc.pop_stmts ();
	VType *st = v.ok () ? unalias (v.type) : nullptr;
	if (st && st->kind == TK_SUM)
	  {
	    fc.add (pre);
	    tree s = v.lvalue ? v.t : save_to_tmp (fc, v.t);
	    const std::vector<VType *> &vs = sum_variants (st);
	    tree res = build_v_string (v.type->name);
	    for (size_t n = vset->size (); n-- > 0;)
	      {
		int i = (*vset)[n];
		if (i < 0 || (size_t) i >= vs.size () || !vs[i])
		  continue;
		res = build3 (COND_EXPR, gcc_string_type (),
			      build2 (EQ_EXPR, boolean_type_node, sum_tag (s),
				      build_int_cst (unsigned_type_node, i)),
			      build_v_string (vs[i]->name), res);
	      }
	    return Value (res, bt.string);
	  }
      }
  VType *t = nullptr;
  /* typeof(T.key_type), typeof(typeof[T]().value_type)...: the type that
     the property names, as with the official compiler.  */
  if (!e->type && e->a && e->a->kind == E_SELECTOR
      && type_meta_name_p (e->a->name))
    t = comptime_type_expr (fc, e->a);
  if (t)
    ;
  else if (e->type)
    t = fc.resolve (e->type);
  else if (VType *rt_ = reflected_type (fc, e->a))
    t = rt_;
  else
    {
      fc.push_stmts ();
      Value v = lower_expr (fc, e->a);
      tree pre = fc.pop_stmts ();
      /* As with the official compiler, typeof of a sum, read from a
	 place, is the name of the variant it holds, and that of a literal
	 is `int literal` or `float literal`.  */
      if (v.ok () && unalias (v.type)->kind == TK_SUM && v.lvalue
	  && expr_path (e->a, vpath))
	{
	  fc.add (pre);
	  VType *st = unalias (v.type);
	  const std::vector<VType *> &vs = sum_variants (st);
	  tree res = build_v_string (v.type->name);
	  for (size_t i = vs.size (); i-- > 0;)
	    if (vs[i])
	      res = build3 (COND_EXPR, gcc_string_type (),
			    build2 (EQ_EXPR, boolean_type_node, sum_tag (v.t),
				    build_int_cst (unsigned_type_node, i)),
			    build_v_string (vs[i]->name), res);
	  return Value (res, bt.string);
	}
      /* And that of a reference to a sum, read once, is the name of the
	 variant that the sum holds, or `unknown Sum` for nil.  */
      if (v.ok () && unalias (v.type)->kind == TK_PTR
	  && unalias (v.type)->elem
	  && unalias (unalias (v.type)->elem)->kind == TK_SUM)
	{
	  fc.add (pre);
	  VType *sty = unalias (v.type)->elem;
	  VType *st = unalias (sty);
	  tree p = save_to_tmp (fc, v.t);
	  tree s = build_simple_mem_ref (p);
	  const std::vector<VType *> &vs = sum_variants (st);
	  tree res = build_v_string (sty->name);
	  for (size_t i = vs.size (); i-- > 0;)
	    if (vs[i])
	      res = build3 (COND_EXPR, gcc_string_type (),
			    build2 (EQ_EXPR, boolean_type_node, sum_tag (s),
				    build_int_cst (unsigned_type_node, i)),
			    build_v_string (vs[i]->name), res);
	  res = build3 (COND_EXPR, gcc_string_type (),
			build2 (EQ_EXPR, boolean_type_node, p,
				build_int_cst (TREE_TYPE (p), 0)),
			build_v_string ("unknown " + sty->name), res);
	  return Value (res, bt.string);
	}
      if (v.ok () && v.type->kind == TK_INT_LIT)
	return Value (build_v_string ("int literal"), bt.string);
      if (v.ok () && v.type->kind == TK_FLOAT_LIT)
	return Value (build_v_string ("float literal"), bt.string);
      t = default_literal (v).type;
      /* A struct literal of an alias is one of the struct that it names,
	 as with the official compiler.  */
      if (v.ok () && t->kind == TK_ALIAS && unalias (t)->kind == TK_STRUCT
	  && strip_parens (e->a)->kind == E_STRUCT_INIT)
	t = unalias (t);
      if (v.ok ())
	t = issue_arith_type (e->a, typeof_narrowed (fc, e->a, t));
    }
  if (is_error (t))
    return error_value ();
  if (!e->type && variadic_param_p (fc, e->a, t))
    return Value (build_v_string ("..." + unalias (t)->elem->name),
		  bt.string);
  return Value (build_v_string (t->name), bt.string);
}

static Value
lower_sizeof (FnCtx &fc, Expr *e)
{
  VType *t = nullptr;
  /* sizeof(field) of a reflection loop's field: that of its type.  */
  if (VType *ft = reflected_field_operand (fc, e))
    {
      tree gt = gcc_type (ft);
      tree sz = gt == void_type_node ? size_zero_node : TYPE_SIZE_UNIT (gt);
      return Value (fold_convert (gcc_type (bt.u32), sz), bt.u32);
    }
  /* As with the official compiler, sizeof(c'...') is that of the C
     string's bytes, its terminating zero included.  */
  if (!e->type && e->a && strip_parens (e->a)->kind == E_STRING
      && strip_parens (e->a)->str_kind == 'c')
    return Value (build_int_cst (gcc_type (bt.u32),
				 strip_parens (e->a)->name.size () + 1),
		  bt.u32);
  /* A variable or a constant named like a type, as a global `byte`, is
     the variable, as with the official compiler.  */
  if (e->type && e->type->kind == TR_NAME && e->type->mod.empty ()
      && e->type->args.empty ()
      && (fc.lookup_var (e->type->name)
	  || (fc.mod && (find_global (fc.mod, e->type->name)
			 || find_const (fc.mod, e->type->name)))))
    {
      Expr id;
      id.kind = E_IDENT;
      id.name = e->type->name;
      id.loc = e->loc;
      fc.push_stmts ();
      bool saved = fc.discard;
      fc.discard = true;
      Value v = lower_expr (fc, &id);
      fc.discard = saved;
      fc.pop_stmts ();
      if (v.ok ())
	t = v.type;
    }
  if (t)
    ;
  else if (e->type)
    t = fc.resolve (e->type);
  else
    {
      /* sizeof(Name) may name a type, and sizeof(typeof(x)) the type
	 of x, as with the official compiler.  */
      VType *tt = nullptr;
      Expr *a = strip_parens (e->a);
      if (is_type_expr (fc, e->a, &tt))
	t = tt;
      else if (a->kind == E_TYPEOF && (a->type || a->a))
	{
	  if (a->type)
	    t = fc.resolve (a->type);
	  else
	    {
	      WholeValue whole (fc, a->a);
	      fc.push_stmts ();
	      Value v = lower_expr (fc, a->a);
	      fc.pop_stmts ();
	      t = default_literal (v).type;
	    }
	}
      else
	{
	  WholeValue whole (fc, e->a);
	  fc.push_stmts ();
	  Value v = lower_expr (fc, e->a);
	  fc.pop_stmts ();
	  t = default_literal (v).type;
	}
    }
  if (is_error (t) || unknown_c_layout (t, e->loc))
    return error_value ();
  tree gt = gcc_type (t);
  tree sz = gt == void_type_node ? size_zero_node : TYPE_SIZE_UNIT (gt);
  return Value (fold_convert (gcc_type (bt.u32), sz), bt.u32);
}

static Value
lower_offsetof (FnCtx &fc, Expr *e)
{
  VType *t = fc.resolve (e->type);
  if (is_error (t))
    return error_value ();
  tree f = field_decl (unalias (t), e->name);
  if (!f)
    {
      error_at (e->loc, "%qs has no field %qs", t->name.c_str (),
		e->name.c_str ());
      return error_value ();
    }
  return Value (fold_convert (gcc_type (bt.u32), byte_position (f)), bt.u32);
}

/* The text that dump shows for V: as the official compiler, a string as
   itself, without quotes, a reference as `&` and what it refers to, at
   any depth, or `&nil`, and a voidptr as its address without 0x.  */

static tree
dump_text (FnCtx &fc, Value v, location_t loc)
{
  VType *u = unalias (v.type);
  if (u->kind == TK_VOIDPTR || u->kind == TK_NIL)
    return build_call_n (rt ("__v_ptr_hex"), 1,
			 fold_convert (ptr_type_node, v.t));
  if (u->kind != TK_PTR)
    {
      Value s = to_string (fc, v, loc, false);
      return s.ok () ? s.t : NULL_TREE;
    }
  /* A reference to an aggregate shows as println shows it, which knows
     the references being shown, for cycles.  */
  VType *base = u;
  while (base->kind == TK_PTR)
    base = unalias (base->elem);
  if (base->kind == TK_STRUCT || base->kind == TK_ARRAY
      || base->kind == TK_MAP || base->kind == TK_SUM
      || base->kind == TK_FIXED)
    return build_call_n (str_fn_decl (v.type), 2, v.t,
			 build_int_cst (integer_type_node, 0));
  tree p = save_to_tmp (fc, v.t);
  Value d (build_simple_mem_ref (p), u->elem);
  d.lvalue = true;
  tree res = fc.tmp (gcc_string_type ());
  fc.push_stmts ();
  tree inner = dump_text (fc, d, loc);
  if (inner)
    fc.add (build2 (MODIFY_EXPR, gcc_string_type (), res,
		    build_call_n (rt ("__v_string_concat"), 2,
				  build_v_string ("&"), inner)));
  tree some = fc.pop_stmts ();
  if (!inner)
    return NULL_TREE;
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (EQ_EXPR, boolean_type_node, p, null_pointer_node),
		  build2 (MODIFY_EXPR, gcc_string_type (), res,
			  build_v_string ("&nil")),
		  some));
  return res;
}

static Value
lower_dump (FnCtx &fc, Expr *e, VType *expected)
{
  WholeValue whole (fc, e->a);
  Value v = lower_expr (fc, e->a,
			generic_call_p (fc, e->a) ? expected : nullptr);
  if (!v.ok ())
    return v;
  v = default_literal (v);
  tree val = save_to_tmp (fc, v.t);
  Value vv (val, v.type);
  vv.lvalue = DECL_P (val);
  vv.src = v.src;
  if (unalias (v.type)->kind == TK_PTR && unalias (v.type)->elem)
    if (LocalVar *lv = v_printed_var (fc, v))
      if (lv->elem_ref)
	{
	  vv = deref (vv);
	  vv.src = nullptr;
	}
  tree text = dump_text (fc, vv, e->loc);
  if (!text)
    return error_value ();
  Value s (text, bt.string);
  /* As the official compiler, a mutable parameter or receiver, also in a
     closure that captures it, and a shared variable, which refer to a
     value elsewhere, show as `&` and that value.  */
  if (e->a->kind == E_IDENT)
    if (LocalVar *lv = fc.lookup_var (e->a->name))
      if (((lv->is_mut_param && lv->is_param && !lv->is_generic_mut)
	   || lv->captured_ref || lv->is_shared)
	  && !(lv->type && unalias (lv->type)->kind == TK_PTR
	       && !lv->is_shared))
	s.t = build_call_n (rt ("__v_string_concat"), 2,
			    build_v_string ("&"), s.t);
  std::string file = loc_file (e->loc);
  size_t slash = file.rfind ('/');
  if (slash != std::string::npos)
    file = file.substr (slash + 1);
  /* The source text of the argument, as the official compiler shows.  */
  std::string shown = e->name.empty () ? expr_to_string (e->a) : e->name;
  std::string prefix = "[" + file + ":" + std::to_string (loc_line (e->loc))
		       + "] " + shown + ": ";
  tree parts = fc.tmp (build_array_type_nelts (gcc_string_type (), 2));
  fc.add (build2 (MODIFY_EXPR, gcc_string_type (),
		  build4 (ARRAY_REF, gcc_string_type (), parts, size_int (0),
			  NULL_TREE, NULL_TREE), build_v_string (prefix)));
  fc.add (build2 (MODIFY_EXPR, gcc_string_type (),
		  build4 (ARRAY_REF, gcc_string_type (), parts, size_int (1),
			  NULL_TREE, NULL_TREE), s.t));
  v_mark_addressable (parts);
  tree joined = build_call_n (rt ("__v_string_concat_n"), 2, isize_cst (2),
			      build_fold_addr_expr (parts));
  fc.add (build_call_n (rt ("__v_print"), 3, joined,
			build_int_cst (integer_type_node, 2),
			build_int_cst (integer_type_node, 1)));
  return Value (val, v.type);
}

static Value
lower_tuple (FnCtx &fc, Expr *e, VType *expected)
{
  VType *et = expected ? unalias (expected) : nullptr;
  if (et && (et->kind == TK_OPTION || et->kind == TK_RESULT))
    et = unalias (et->elem);
  std::vector<Value> vals;
  std::vector<VType *> types;
  for (size_t i = 0; i < e->args.size (); i++)
    {
      VType *want = et && et->kind == TK_TUPLE && i < et->elems.size ()
		    ? et->elems[i] : nullptr;
      /* `error(...)` where a result of an IError is expected, among the
	 values of a branch, is its error, as with the official compiler,
	 which takes it for the payload in a return.  */
      bool failure = want && e == fc.branch_tuple
		     && returns_failure (fc, e->args[i], want);
      Value v = lower_expr (fc, e->args[i], failure ? nullptr : want);
      if (failure && v.ok ())
	v = result_error (fc, v, want, e->args[i]->loc);
      else if (want)
	v = convert_to (fc, v, want, e->args[i]->loc);
      v = default_literal (v);
      if (!v.ok ())
	return error_value ();
      if (later_changes (e->args, i))
	{
	  v.t = read_now (fc, v.t);
	  v.lvalue = false;
	}
      vals.push_back (v);
      types.push_back (v.type);
    }
  VType *tt = tuple_of (types);
  tree gt = gcc_type (tt);
  vec<constructor_elt, va_gc> *ce = NULL;
  tree f = TYPE_FIELDS (gt);
  for (auto &v : vals)
    {
      CONSTRUCTOR_APPEND_ELT (ce, f, v.t);
      f = DECL_CHAIN (f);
    }
  return Value (build_constructor (gt, ce), tt);
}

Value
lower_expr (FnCtx &fc, Expr *e, VType *expected)
{
  if (!e)
    return error_value ();
  {
    /* Values computed by compile-time evaluation.  */
    Value cv;
    if (ctfe_lower (fc, e, &cv))
      return cv;
  }
  /* A single read of a shared map or array locks it by itself.  */
  bool array_op = false, changes = false;
  if (Expr *m = self_locking_read (e, &array_op, &changes))
    {
      tree blk;
      std::string name;
      bool arr = false;
      if (!fc.discard && !fc.type_only
	  && unlocked_shared_map (fc, m, &blk, &name, &arr)
	  && (arr || !array_op))
	return with_shared_locked (fc, blk, name, !changes, [&] () {
	  return lower_expr (fc, e, expected);
	});
    }
  location_t saved = input_location;
  if (e->loc != UNKNOWN_LOCATION)
    input_location = e->loc;
  Value r;
  switch (e->kind)
    {
    case E_INT:
      /* In a translated file, a literal too wide for an int has the type
	 that C gives it, whatever is expected.  */
      if (translated_code (fc))
	{
	  Value l = c_wide_literal (e->name, int_literal (e->name, nullptr,
							  e->loc));
	  if (l.ok () && l.type->kind != TK_INT_LIT)
	    {
	      r = l;
	      break;
	    }
	}
      r = int_literal (e->name, expected, e->loc);
      if (r.ok () && r.type->kind == TK_INT_LIT && integer_zerop (r.t)
	  && !null_allowed (fc, e))
	r.null_const = true;
      break;
    case E_FLOAT:
      r = float_literal (e->name, expected);
      break;
    case E_STRING:
      r = string_literal (e);
      break;
    case E_INTERP:
      r = lower_string_interp (fc, e);
      break;
    case E_CHAR:
      r = char_literal (e->name, expected, e->loc);
      break;
    case E_BOOL:
      r = Value (build_bool (e->flag), bt.bool_);
      break;
    case E_NONE:
      if (expected && unalias (expected)->kind == TK_OPTION)
	r = option_none (expected);
      else
	r = Value (null_pointer_node, bt.none);
      break;
    case E_NIL:
      /* As with the official V compiler, outside unsafe code a nil is a
	 voidptr, or compared, or passed to a C function, but no null
	 reference.  */
      if (expected && unalias (expected)->kind == TK_PTR
	  && !null_allowed (fc, e)
	  && unsafe_rule (fc, e->loc, unless_generic (fc, Upstream::error),
			  "%<nil%> is only allowed in %<unsafe%> code"))
	{
	  r = error_value ();
	  break;
	}
      if (expected && (unalias (expected)->kind == TK_PTR
		       || unalias (expected)->kind == TK_VOIDPTR))
	r = Value (fold_convert (gcc_type (expected), null_pointer_node),
		   expected);
      else
	r = Value (null_pointer_node, bt.nil);
      break;
    case E_IDENT:
      if (fc.ct_fold)
	if (Expr *init = comptime_local_init (fc, e))
	  {
	    r = lower_expr (fc, init, expected);
	    break;
	  }
      r = lower_ident (fc, e, expected);
      break;
    case E_AT:
      r = lower_at_ident (fc, e);
      break;
    case E_SELECTOR:
      r = lower_selector (fc, e, expected);
      break;
    case E_INDEX:
      r = lower_index (fc, e, false);
      /* An element of an array of shared values, as a shared field.  */
      r = shared_field_value (fc, e, r, true);
      /* A smart cast of an element: `if a[0] is T { a[0].f }`.  */
      if (r.ok ())
	r = apply_smartcast (fc, e, r);
      break;
    case E_RANGE:
      error_at (e->loc, "a range is not a value here");
      r = error_value ();
      break;
    case E_CALL:
      r = lower_call (fc, e, expected);
      break;
    case E_PREFIX:
      {
	ConstInfo *saved_own = fc.own_const;
	ConstInfo *own = e->op == T_AMP && e->a ? own_constant (fc, e->a)
						: nullptr;
	if (own)
	  fc.own_const = own;
	r = lower_prefix (fc, e, expected);
	fc.own_const = saved_own;
	if (own && r.ok ())
	  {
	    tree at = tree_strip_nop_conversions (r.t);
	    if (TREE_CODE (at) != ADDR_EXPR
		|| get_base_address (TREE_OPERAND (at, 0)) != own->var)
	      {
		error_at (e->loc, "constant %qs depends on itself",
			  own->decl->name.c_str ());
		r = error_value ();
	      }
	  }
      }
      break;
    case E_POSTFIX:
      r = lower_postfix (fc, e);
      break;
    case E_INFIX:
      /* A comparison keeps no handle.  */
      if (e->op == T_EQ || e->op == T_NE)
	discard_threads (e);
      {
	if (e->op == T_AND || e->op == T_OR)
	  {
	    Value a = lower_expr (fc, e->a, bt.bool_);
	    /* Statements generated for the right operand must only run
	       when it is evaluated.  */
	    fc.push_stmts ();
	    fc.push_scope ();
	    /* Smart casts from the left operand apply to the right one.  */
	    extern void add_cond_smartcasts (FnCtx &fc, Expr *cond, bool when);
	    add_cond_smartcasts (fc, e->a, e->op == T_AND);
	    Value b = lower_expr (fc, e->b, bt.bool_);
	    fc.pop_scope ();
	    tree pre = fc.pop_stmts ();
	    if (b.ok () && !tsi_end_p (tsi_start (pre)))
	      b.t = build2 (COMPOUND_EXPR, TREE_TYPE (b.t), pre, b.t);
	    r = build_binop (fc, e->op, a, b, e->loc);
	    break;
	  }
	if (e->op == T_ARROW)
	  {
	    /* Channel send.  */
	    Value ch = lower_expr (fc, e->a);
	    if (!ch.ok ())
	      {
		r = ch;
		break;
	      }
	    VType *ct = unalias (ch.type);
	    if (ct->kind != TK_CHAN)
	      {
		error_at (e->loc, "cannot send to a value of type %qs",
			  ch.type->name.c_str ());
		r = error_value ();
		break;
	      }
	    /* `ch <- v or { ... }`: unless V is an option or a result, the
	       or block is the send's, which runs it when the channel is
	       closed, as with the official compiler.  */
	    Expr *val = e->b;
	    Block *or_block = nullptr;
	    if (val->kind == E_OR && val->or_kind == OR_BLOCK && val->a)
	      {
		/* Its type only.  */
		bool saved = fc.discard;
		fc.discard = true;
		fc.push_stmts ();
		Value tv = lower_expr (fc, val->a, ct->elem);
		fc.pop_stmts ();
		fc.discard = saved;
		VType *vu = tv.ok () ? unalias (tv.type) : nullptr;
		if (vu && vu->kind != TK_OPTION && vu->kind != TK_RESULT)
		  {
		    or_block = val->block;
		    val = val->a;
		  }
	      }
	    /* As with the official compiler, a nil is sent only cast.  */
	    if (nil_literal_p (val) && fc.subst.empty ()
		&& !translated_code (fc))
	      {
		error_at (val->loc, "cannot use %<<-%> with %<nil%>");
		r = error_value ();
		break;
	      }
	    Value v = lower_expr (fc, val, ct->elem);
	    v = stored_value (fc, v, ct->elem, val->loc);
	    if (!v.ok ())
	      {
		r = v;
		break;
	      }
	    tree tmp = save_to_tmp (fc, v.t);
	    if (!DECL_P (tmp))
	      {
		tree t2 = fc.tmp (TREE_TYPE (tmp));
		fc.add (build2 (MODIFY_EXPR, TREE_TYPE (t2), t2, tmp));
		tmp = t2;
	      }
	    v_mark_addressable (tmp);
	    tree st = save_to_tmp (fc, build_call_n (rt ("__v_chan_push"), 2,
						     ch.t,
						     build_fold_addr_expr
						       (tmp)));
	    tree closed = build_panic ("cannot push on a closed channel",
				       e->loc);
	    if (or_block)
	      {
		fc.push_stmts ();
		lower_block_value (fc, or_block, bt.void_);
		closed = fc.pop_stmts ();
	      }
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (NE_EXPR, boolean_type_node, st,
				    integer_zero_node),
			    closed, build_empty_stmt (e->loc)));
	    r = Value (build_empty_stmt (e->loc), bt.void_);
	    break;
	  }
	if (e->op == K_IN || e->op == T_NOT_IN)
	  {
	    bool neg = e->op == T_NOT_IN;
	    /* x in []: an empty array of x's type holds nothing.  */
	    if (e->b->kind == E_ARRAY_LIT && e->b->args.empty ()
		&& !e->b->type && !e->b->flag)
	      {
		Value x = lower_expr (fc, e->a);
		if (!x.ok ())
		  {
		    r = x;
		    break;
		  }
		tree res = build_bool (neg);
		if (TREE_SIDE_EFFECTS (x.t))
		  res = build2 (COMPOUND_EXPR, TREE_TYPE (res), x.t, res);
		r = Value (res, bt.bool_);
		break;
	      }
	    /* x in [A, B] of a sum X and types: whether X holds one of them,
	       as with the official compiler.  */
	    std::string xpath;
	    if (e->b->kind == E_ARRAY_LIT && !e->b->args.empty ()
		&& expr_path (e->a, xpath))
	      {
		VType *xt = expr_static_type (fc, e->a);
		VType *xu = xt ? unalias (xt) : nullptr;
		while (xu && xu->kind == TK_PTR)
		  xu = unalias (xu->elem);
		bool types = xu && xu->kind == TK_SUM;
		std::vector<TypeRef *> trs;
		for (Expr *el : e->b->args)
		  {
		    if (!types)
		      break;
		    VType *pt = nullptr;
		    TypeRef *tr = nullptr;
		    if (el->kind == E_TYPE)
		      tr = el->type;
		    else if ((el->kind == E_IDENT
			      || (el->kind == E_SELECTOR && el->a
				  && el->a->kind == E_IDENT))
			     && is_type_expr (fc, el, &pt) && pt)
		      {
			tr = new TypeRef ();
			tr->kind = TR_NAME;
			tr->loc = el->loc;
			if (el->kind == E_IDENT)
			  {
			    tr->name = el->name;
			    tr->mod = el->mod;
			  }
			else
			  {
			    tr->mod = el->a->name;
			    tr->name = el->name;
			  }
			tr->args = el->targs;
		      }
		    if (!tr)
		      types = false;
		    else
		      trs.push_back (tr);
		  }
		if (types)
		  {
		    tree res = NULL_TREE;
		    for (TypeRef *tr : trs)
		      {
			Expr *is = new_expr (E_IS, e->loc);
			is->a = e->a;
			is->type = tr;
			Value c = lower_is (fc, is);
			if (!c.ok ())
			  {
			    res = error_mark_node;
			    break;
			  }
			res = res ? build2 (TRUTH_ORIF_EXPR, boolean_type_node,
					    res, c.t) : c.t;
		      }
		    if (res == error_mark_node)
		      {
			r = error_value ();
			break;
		      }
		    if (neg)
		      res = build1 (TRUTH_NOT_EXPR, boolean_type_node, res);
		    r = Value (res, bt.bool_);
		    break;
		  }
	      }
	    /* x in [a, b, c]: compare without building an array.  */
	    if (e->b->kind == E_ARRAY_LIT && !e->b->args.empty ())
	      {
		/* `.b in [Kind.a, Kind.b]`: the shorthand of the type of the
		   elements, as with the official compiler.  */
		VType *x_want = nullptr;
		if (strip_parens (e->a)->kind == E_ENUM_VAL)
		  x_want = expr_type_quiet (fc, e->b->args[0]);
		Value x = lower_expr (fc, e->a, x_want);
		if (!x.ok ())
		  {
		    r = x;
		    break;
		  }
		Value first = lower_expr (fc, e->b->args[0],
					  x.type->kind == TK_INT_LIT
					  ? nullptr : x.type);
		if (x.type->kind == TK_INT_LIT && first.ok ())
		  x = convert_to (fc, x, default_literal (first).type, e->loc);
		x.t = save_to_tmp (fc, x.t);
		tree acc = NULL_TREE;
		for (size_t i = 0; i < e->b->args.size (); i++)
		  {
		    Value y = i == 0 ? first
				     : lower_expr (fc, e->b->args[i], x.type);
		    if (!y.ok ())
		      continue;
		    if (e->b->args[i]->kind == E_ENUM_VAL && i == 0)
		      y = lower_enum_shorthand (fc, e->b->args[i]->name,
						x.type, e->b->args[i]->loc);
		    if (y.ok ()
			&& ((!comparable_p (fc, x, y)
			     && !(unalias (y.type)->kind == TK_SUM
				  && sum_variant_index (unalias (y.type),
							x.type) >= 0))
			    || (unalias (x.type)->kind == TK_INT
				&& unalias (y.type)->kind == TK_FLOAT
				&& fc.subst.empty ())))
		      {
			error_at (e->b->args[i]->loc, "cannot compare %qs "
				  "with %qs", x.type->name.c_str (),
				  y.type->name.c_str ());
			acc = NULL_TREE;
			break;
		      }
		    Value eq = build_eq (fc, x, y, e->loc, false);
		    if (!eq.ok ())
		      continue;
		    acc = acc ? build2 (TRUTH_ORIF_EXPR, boolean_type_node,
					acc, eq.t) : eq.t;
		  }
		if (!acc)
		  {
		    r = error_value ();
		    break;
		  }
		if (neg)
		  acc = build1 (TRUTH_NOT_EXPR, boolean_type_node, acc);
		r = Value (acc, bt.bool_);
		break;
	      }
	    if (e->b->kind == E_RANGE)
	      {
		Value x = lower_expr (fc, e->a);
		Value lo = lower_expr (fc, e->b->a, x.ok () ? x.type : nullptr);
		Value hi = lower_expr (fc, e->b->b, x.ok () ? x.type : nullptr);
		if (!x.ok () || !lo.ok () || !hi.ok ())
		  {
		    r = error_value ();
		    break;
		  }
		x.t = save_to_tmp (fc, x.t);
		Value c1 = build_compare (fc, T_GE, x, lo, e->loc);
		Value c2 = build_compare (fc, e->b->flag ? T_LE : T_LT, x, hi,
					  e->loc);
		if (!c1.ok () || !c2.ok ())
		  {
		    r = error_value ();
		    break;
		  }
		tree t = build2 (TRUTH_ANDIF_EXPR, boolean_type_node, c1.t,
				 c2.t);
		if (neg)
		  t = build1 (TRUTH_NOT_EXPR, boolean_type_node, t);
		r = Value (t, bt.bool_);
		break;
	      }
	    /* As with the official compiler, what is looked for is
	       evaluated before where it is looked for.  */
	    Value pre;
	    bool have_pre = false;
	    if (VType *st = expr_type_quiet (fc, e->b))
	      {
		VType *su = unalias (st);
		while (su->kind == TK_PTR && su->elem)
		  su = unalias (su->elem);
		if ((su->kind == TK_MAP || su->kind == TK_ARRAY
		     || su->kind == TK_FIXED) && su->elem)
		  {
		    pre = lower_expr (fc, e->a, su->elem);
		    if (su->kind == TK_MAP)
		      pre = stored_value (fc, pre, su->elem, e->a->loc);
		    else
		      pre = searched_value (fc, pre, su->elem, e->a->loc);
		    if (!pre.ok ())
		      {
			r = pre;
			break;
		      }
		    if (!fc.discard && !TREE_CONSTANT (pre.t))
		      pre.t = save_to_tmp (fc, pre.t);
		    have_pre = true;
		  }
	      }
	    Value coll = lower_expr (fc, e->b);
	    if (!coll.ok ())
	      {
		r = coll;
		break;
	      }
	    while (unalias (coll.type)->kind == TK_PTR)
	      coll = deref (coll);
	    VType *ct = unalias (coll.type);
	    if (ct->kind == TK_MAP)
	      {
		Value k = have_pre ? pre : lower_expr (fc, e->a, ct->elem);
		k = stored_value (fc, k, ct->elem, e->a->loc);
		if (!k.ok ())
		  {
		    r = k;
		    break;
		  }
		tree kp = map_key_ptr (fc, k, ct->elem);
		tree t = build2 (NE_EXPR, boolean_type_node,
				 build_call_n (rt ("__v_map_get"), 2, coll.t,
					       kp), null_pointer_node);
		if (neg)
		  t = build1 (TRUTH_NOT_EXPR, boolean_type_node, t);
		r = Value (t, bt.bool_);
		break;
	      }
	    if (ct->kind == TK_ARRAY || ct->kind == TK_FIXED)
	      {
		Value x = have_pre ? pre : lower_expr (fc, e->a, ct->elem);
		if (!have_pre)
		  x = searched_value (fc, x, ct->elem, e->a->loc);
		if (!x.ok ())
		  {
		    r = x;
		    break;
		  }
		Value c = array_contains (fc, coll, x, e->loc);
		if (c.ok () && neg)
		  c.t = build1 (TRUTH_NOT_EXPR, boolean_type_node, c.t);
		r = c;
		break;
	      }
	    error_at (e->loc, "%<in%> needs an array, a map or a range, not "
			      "%qs", coll.type->name.c_str ());
	    r = error_value ();
	    break;
	  }
	/* Arrays: a << b appends.  */
	if (e->op == T_SHL)
	  {
	    /* Also in parentheses, as `(*p) << x`.  */
	    VType *lt = expr_static_type (fc, strip_parens (e->a));
	    if (lt && (unalias (lt)->kind == TK_ARRAY
		       || (unalias (lt)->kind == TK_PTR
			   && unalias (unalias (lt)->elem)->kind == TK_ARRAY)))
	      {
		/* Nor is one appended to an array.  */
		check_ref_of_const (fc, e->b);
		/* An array in a map or in an array is resolved after the
		   value, which can change where it is, as with the official
		   compiler, but for its indexes.  */
		Expr *target = strip_parens (e->a);
		bool late = late_place_p (fc, target, e->b);
		tree arr_stmts = NULL_TREE;
		if (late)
		  {
		    fc.push_scope ();
		    target = pre_evaluate_indexes (fc, target);
		    fc.push_stmts ();
		  }
		bool saved_up = fc.unlocked_place;
		fc.unlocked_place = unlocked_place_p (fc, target);
		Value arr = lower_lvalue (fc, target);
		fc.unlocked_place = saved_up;
		if (late)
		  {
		    arr_stmts = fc.pop_stmts ();
		    fc.pop_scope ();
		  }
		if (!arr.ok ())
		  {
		    r = arr;
		    break;
		  }
		while (unalias (arr.type)->kind == TK_PTR)
		  arr = deref_place (arr);
		std::string locked;
		if (!arr.is_mut)
		  locked = read_locked_part (fc, e->a);
		if (!locked.empty ())
		  {
		    /* The official compiler misses the variables.  */
		    if (stricter_rule (e->loc,
				       locked.find ('.') == std::string::npos
				       ? Upstream::none : Upstream::error,
				       "%qs has an %<rlock%> but needs a "
				       "%<lock%>", locked.c_str ()))
		      {
			r = error_value ();
			break;
		      }
		  }
		else if (!arr.is_mut && fc.unsafe_depth == 0 && !fc.unsafe_fn)
		  {
		    error_at (e->loc, "%qs is immutable, declare it with "
				      "%<mut%> to append to it",
			      expr_to_string (e->a).c_str ());
		    r = error_value ();
		    break;
		  }
		VType *at = unalias (arr.type);
		bool many = false;
		Expr *rhs = e->b;
		bool spread = rhs->kind == E_SPREAD;
		if (spread)
		  {
		    many = true;
		    rhs = rhs->a;
		  }
		/* An array literal of arrays as deep as the elements, as
		   [[3], [4, 5]] or [[]] for an array of arrays of ints, is
		   appended element by element, as with the official V
		   compiler, and so is one of values that are no array for an
		   array of a sum without arrays among its variants.  */
		if (!many && rhs->kind == E_ARRAY_LIT && !rhs->flag
		    && !rhs->args.empty ())
		  {
		    int ld = 0;
		    for (Expr *x = rhs; x && x->kind == E_ARRAY_LIT && !x->flag;
			 x = x->args.empty () ? nullptr : x->args[0])
		      ld++;
		    int ed = 0;
		    for (VType *x = unalias (at->elem); x->kind == TK_ARRAY;
			 x = unalias (x->elem))
		      ed++;
		    if (ed > 0 && ld == ed + 1)
		      many = true;
		    VType *ue = unalias (at->elem);
		    if (ld == 1 && ue->kind == TK_SUM)
		      {
			bool arrays = false;
			for (VType *vt : sum_variants (ue))
			  if (unalias (vt)->kind == TK_ARRAY
			      || unalias (vt)->kind == TK_FIXED)
			    arrays = true;
			if (!arrays)
			  many = true;
		      }
		  }
		/* An array literal whose elements are of the element type,
		   as [path] for an array of arrays, is appended element by
		   element, as with the official V compiler.  */
		if (!many && rhs->kind == E_ARRAY_LIT && !rhs->args.empty ())
		  {
		    VType *ft = expr_static_type (fc, rhs->args[0]);
		    /* Of an interface that they implement too, and fixed
		       array literals.  */
		    if (!ft && (unalias (at->elem)->kind == TK_IFACE
				|| (rhs->args[0]->kind == E_ARRAY_LIT
				    && rhs->args[0]->flag)))
		      ft = expr_type_quiet (fc, rhs->args[0]);
		    if (ft && !is_error (ft)
			&& (assignable (ft, at->elem)
			    || (unalias (at->elem)->kind == TK_IFACE
				&& type_implements (ft, unalias (at->elem)))
			    /* Fixed arrays of the elements of the arrays
			       that the elements are, which are copied.  */
			    || (unalias (ft)->kind == TK_FIXED
				&& unalias (at->elem)->kind == TK_ARRAY
				&& unalias (unalias (ft)->elem)
				   == unalias (unalias (at->elem)->elem))))
		      many = true;
		  }
		/* So is an if or a match whose branches are arrays of the
		   element type, which the element type must not be expected
		   of.  */
		if (!many && (rhs->kind == E_IF || rhs->kind == E_MATCH)
		    && unalias (at->elem)->kind != TK_IFACE)
		  {
		    /* Its type, of a quiet lowering for it only.  */
		    diagnostics::buffer quiet (*global_dc);
		    diagnostics::buffer *saved_buf
		      = global_dc->get_diagnostic_buffer ();
		    global_dc->set_diagnostic_buffer (&quiet);
		    fc.push_stmts ();
		    bool saved_discard = fc.discard;
		    fc.discard = true;
		    Value tv = lower_expr (fc, rhs);
		    fc.discard = saved_discard;
		    fc.pop_stmts ();
		    global_dc->clear_diagnostic_buffer (quiet);
		    global_dc->set_diagnostic_buffer (saved_buf);
		    VType *bt_ = tv.ok () ? tv.type : nullptr;
		    VType *bu = bt_ && !is_error (bt_) ? unalias (bt_) : nullptr;
		    if (bu && bu->kind == TK_ARRAY
			&& unalias (bu->elem) == unalias (at->elem))
		      many = true;
		  }
		/* As with the official compiler, a value appended to an array
		   of shared values gets a lock of its own.  */
		VType *ush = unalias (at->elem);
		bool to_shared = !many && ush->kind == TK_SHARED;
		Value v = lower_expr (fc, rhs, many ? arr.type
					      : to_shared ? ush->elem
					      : at->elem);
		if (!v.ok ())
		  {
		    r = v;
		    break;
		  }
		if (to_shared && unalias (v.type) != ush)
		  {
		    v = convert_to (fc, v, ush->elem, rhs->loc, "append");
		    if (!v.ok ())
		      {
			r = v;
			break;
		      }
		    v = Value (new_shared_block (fc, at->elem, v.t), at->elem);
		  }
		if (late)
		  {
		    v = value_to_tmp (fc, v);
		    fc.add (arr_stmts);
		  }
		/* As with the official compiler, a nil is appended only
		   cast.  */
		if (nil_literal_p (rhs) && fc.subst.empty ()
		    && !translated_code (fc))
		  {
		    error_at (rhs->loc, "cannot use %<<<%> with %<nil%>");
		    r = error_value ();
		    break;
		  }
		/* As with the official compiler, `a << ...x` of a value X
		   that is no array appends it.  */
		if (spread && unalias (v.type)->kind != TK_ARRAY
		    && unalias (v.type)->kind != TK_FIXED)
		  many = false;
		if (!many && unalias (v.type)->kind == TK_ARRAY
		    && unalias (unalias (v.type)->elem) == unalias (at->elem)
		    && !(unalias (at->elem)->kind == TK_SUM
			 && holds_whole (v.type, at->elem)
			 && !(strip_parens (rhs)->kind == E_CALL
			      || (strip_parens (rhs)->kind == E_OR
				  && strip_parens (rhs)->a
				  && strip_parens (rhs)->a->kind == E_CALL))))
		  /* As with the official compiler, an array that is a
		     variant of the sum is one element, but for the result of
		     a call, which appends its elements.  An array of an
		     interface appends its elements, also of an interface
		     that the array implements.  */
		  many = true;
		/* As with the official compiler, an array whose elements
		   implement the interface that the elements are of, but
		   that does not itself, appends its elements, converted.  */
		if (!many && unalias (v.type)->kind == TK_ARRAY
		    && elems_to_iface (v.type, at->elem)
		    && !holds_whole (v.type, at->elem))
		  many = true;
		/* So does an array of fixed arrays appended to an array of
		   arrays of their elements, which copies each.  */
		if (!many && unalias (v.type)->kind == TK_ARRAY
		    && unalias (unalias (v.type)->elem)->kind == TK_FIXED
		    && unalias (at->elem)->kind == TK_ARRAY
		    && unalias (unalias (unalias (v.type)->elem)->elem)
		       == unalias (unalias (at->elem)->elem))
		  many = true;
		if (!many && unalias (v.type)->kind == TK_FIXED
		    && unalias (unalias (v.type)->elem) == unalias (at->elem))
		  {
		    /* Append the elements of a fixed array.  */
		    tree fa = addr_of (fc, v);
		    tree addr = addr_of (fc, arr);
		    fc.add (build_call_n (rt ("__v_array_push_many"), 4, addr,
					  fold_convert (ptr_type_node, fa),
					  isize_cst (unalias (v.type)->len),
					  elem_size_tree (at->elem)));
		    r = Value (build_empty_stmt (e->loc), bt.void_);
		    break;
		  }
		r = array_push (fc, arr, v, e->loc, many);
		break;
	      }
	  }
	/* A nil or a 0 compared with a reference.  */
	size_t n_null_ok = fc.null_ok.size ();
	if (e->op == T_EQ || e->op == T_NE)
	  {
	    fc.null_ok.push_back (strip_parens (e->a));
	    fc.null_ok.push_back (strip_parens (e->b));
	  }
	Value a, b;
	infix_operands (fc, e, expected, a, b);
	r = compare_narrowed_sum (fc, e, a, b);
	if (!r.t)
	  r = build_binop (fc, e->op, a, b, e->loc);
	fc.null_ok.resize (n_null_ok);
	break;
      }
    case E_IS:
      r = lower_is (fc, e);
      break;
    case E_AS:
      r = lower_as (fc, e);
      break;
    case E_STRUCT_INIT:
      r = lower_struct_init (fc, e, expected);
      break;
    case E_ARRAY_LIT:
    case E_ARRAY_INIT:
      /* The untyped `array' gives an array literal no element type.  */
      if (expected && unalias (expected)->kind == TK_ARRAY
	  && unalias (unalias (expected)->elem)->kind == TK_VOID)
	expected = nullptr;
      r = lower_array_lit (fc, e, expected);
      break;
    case E_MAP_LIT:
      r = lower_map_lit (fc, e, expected);
      break;
    case E_CHAN_INIT:
      {
	VType *t = fc.resolve (e->type);
	if (is_error (t) || unalias (t)->kind != TK_CHAN)
	  {
	    r = error_value ();
	    break;
	  }
	tree cap = isize_cst (0);
	for (size_t i = 0; i < e->names.size (); i++)
	  if (e->names[i] == "cap")
	    {
	      Value c = lower_expr (fc, e->args[i], bt.int_);
	      c = index_value (fc, c, e->args[i]->loc);
	      if (c.ok ())
		cap = c.t;
	    }
	r = Value (build_call_n (rt ("__v_chan_new"), 2,
				 elem_size_tree (unalias (t)->elem), cap), t);
	break;
      }
    case E_IF:
      r = lower_if (fc, e, expected, false);
      break;
    case E_MATCH:
      r = lower_match (fc, e, expected, false);
      break;
    case E_SELECT:
    case E_LOCK:
      {
	extern Value lower_select (FnCtx &fc, Expr *e, bool is_stmt);
	extern Value lower_lock (FnCtx &fc, Expr *e, VType *expected);
	r = e->kind == E_SELECT ? lower_select (fc, e, false)
				: lower_lock (fc, e, expected);
	break;
      }
    case E_OR:
      r = lower_or (fc, e, expected);
      break;
    case E_FN_LIT:
      r = lower_fn_lit (fc, e, expected);
      break;
    case E_LAMBDA:
      if (expected && unalias (expected)->kind == TK_FN)
	r = lower_lambda_as_fn (fc, e, unalias (expected));
      /* Of the function of an option, `?fn ()`, which then holds it, as
	 with the official compiler.  */
      else if (expected && unalias (expected)->kind == TK_OPTION
	       && unalias (expected)->elem
	       && unalias (unalias (expected)->elem)->kind == TK_FN)
	r = lower_lambda_as_fn (fc, e, unalias (unalias (expected)->elem));
      else
	{
	  error_at (e->loc, "lambda expressions can only be used where a "
			    "function type is expected");
	  r = error_value ();
	}
      break;
    case E_UNSAFE:
      {
	bool unused = fc.unused_value == e;
	fc.unsafe_depth++;
	Value v = lower_block_value (fc, e->block, expected, true, unused);
	fc.unsafe_depth--;
	if (v.type && v.type->kind == TK_VOID)
	  {
	    r = Value (build_empty_stmt (e->loc), bt.void_);
	    r.noreturn = v.noreturn;
	  }
	else
	  {
	    r = v;
	    r.unsafe_value = true;
	  }
	break;
      }
    case E_TYPEOF:
      r = lower_typeof (fc, e);
      break;
    case E_SIZEOF:
      r = lower_sizeof (fc, e);
      break;
    case E_OFFSETOF:
      r = lower_offsetof (fc, e);
      break;
    case E_ISREFTYPE:
      {
	VType *t = reflected_field_operand (fc, e);
	if (!t && e->type)
	  t = fc.resolve (e->type);
	if (!t)
	  {
	    fc.push_stmts ();
	    t = lower_expr (fc, e->a).type;
	    fc.pop_stmts ();
	  }
	std::set<VType *> seen;
	r = Value (build_bool (t && type_is_reftype (t, seen)), bt.bool_);
	break;
      }
    case E_DUMP:
      r = lower_dump (fc, e, expected);
      break;
    case E_SPAWN:
      r = lower_spawn (fc, e);
      break;
    case E_ENUM_VAL:
      if (!expected)
	{
	  error_at (e->loc, "cannot infer the enum type of %<.%s%>",
		    e->name.c_str ());
	  r = error_value ();
	}
      else
	r = lower_enum_shorthand (fc, e->name, expected, e->loc);
      break;
    case E_PAREN:
      if (e->a && e->a->kind == E_TUPLE)
	r = lower_tuple (fc, e->a, expected);
      else
	{
	  r = lower_expr (fc, e->a, expected);
	  /* Parentheses do not change what a mut parameter or receiver is,
	     as with the official compiler: the reference to the caller's
	     value.  */
	  if (!r.mut_ref)
	    r.lvalue = false;
	}
      break;
    case E_TYPE:
      error_at (e->loc, "type %qs used as a value",
		typeref_to_string (e->type).c_str ());
      r = error_value ();
      break;
    case E_SPREAD:
      error_at (e->loc, "%<...%> is only allowed in calls and array "
			"literals");
      r = error_value ();
      break;
    case E_COMPTIME_CALL:
      r = lower_comptime_call (fc, e, expected);
      break;
    case E_COMPTIME_SELECTOR:
      r = lower_comptime_selector (fc, e, expected);
      /* A shared field, which a lock block must have locked.  */
      if (r.ok () && e->a && e->b)
	r = shared_field_value (fc, e, r, false);
      if (r.ok () && e->a && (e->b || fc.ct.count (e->name)))
	r = apply_smartcast (fc, e, r);
      break;
    case E_LIKELY:
      {
	Value v = lower_expr (fc, e->a, bt.bool_);
	v = convert_to (fc, v, bt.bool_, e->loc);
	if (!v.ok ())
	  {
	    r = v;
	    break;
	  }
	tree ex = build_call_expr (builtin_decl_explicit (BUILT_IN_EXPECT), 2,
				   fold_convert (long_integer_type_node, v.t),
				   build_int_cst (long_integer_type_node,
						  e->flag ? 1 : 0));
	r = Value (fold_convert (boolean_type_node, ex), bt.bool_);
	break;
      }
    case E_TUPLE:
      r = lower_tuple (fc, e, expected);
      break;
    }
  input_location = saved;
  if (!r.src)
    r.src = e;
  /* Nothing, rather than a failure.  */
  if (!r.t && r.type && r.type->kind == TK_VOID)
    r.t = build_empty_stmt (e->loc);
  if (!r.ok () && !fc.discard && !fc.type_only && !fc.check_only
      && !seen_error ()
      && silent_failure == UNKNOWN_LOCATION)
    silent_failure = e->loc;
  return r;
}

/* What fails without an error leaves code out of the program: report it once
   everything is lowered, if nothing else is wrong.  */

void
report_silent_failure ()
{
  if (silent_failure != UNKNOWN_LOCATION && !seen_error ())
    error_at (silent_failure, "this expression cannot be compiled");
}


bool
is_slice_expr (Expr *e)
{
  return e && e->kind == E_INDEX && e->b && e->b->kind == E_RANGE;
}

/* The slice E, which is written to, as a mutable array variable.  */

Value
lower_slice_view (FnCtx &fc, Expr *e)
{
  bool saved = fc.slice_view;
  fc.slice_view = true;
  Value v = lower_expr (fc, e);
  fc.slice_view = saved;
  if (!v.ok ())
    return v;
  tree tmp = fc.tmp (TREE_TYPE (v.t));
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, v.t));
  Value r (tmp, v.type);
  r.lvalue = true;
  r.is_mut = true;
  return r;
}

} // namespace vfe
