/* v-call.cc -- Lowering of V calls, methods and builtin operations.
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
#include "memmodel.h"
#include "stringpool.h"
#include "stor-layout.h"
#include "fold-const.h"
#include "tree-iterator.h"
#include "gimple-expr.h"
#include "function.h"
#include "v-lower.h"
#include "diagnostics/buffering.h"

namespace vfe {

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

static tree
addressable_tmp (FnCtx &fc, tree value)
{
  tree t = fc.tmp (TREE_TYPE (value));
  v_mark_addressable (t);
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (t), t, value));
  return t;
}

/* ---------------------------------------------------------------------
   Maps.  */

tree
map_key_ptr (FnCtx &fc, Value key, VType *ktype)
{
  Value k = convert_to (fc, key, ktype, UNKNOWN_LOCATION);
  tree t = addressable_tmp (fc, k.t);
  return build_fold_addr_expr (t);
}

Value
map_get (FnCtx &fc, Value m, Value key, location_t loc, bool *found)
{
  (void) found;
  VType *t = unalias (m.type);
  tree kp = map_key_ptr (fc, key, t->elem);
  tree p = save_to_tmp (fc, build_call_n (rt ("__v_map_get"), 2, m.t, kp));
  tree vgt = gcc_type (t->elem2);
  tree res = fc.tmp (vgt);
  /* A missing key gives the default of the value type, as with the
     official compiler: a struct with its field defaults.  */
  tree miss;
  std::string null_field;
  /* But in safe code a value that would hold a null reference is none.  */
  if (!flag_v_issue_compatible && fc.unsafe_depth == 0
      && unalias (t->elem2)->kind != TK_FN
      && null_in_zero (t->elem2, &null_field, false))
    miss = build_panic ("the map has no such key, and the zero value of its "
			"values has null references: handle it with "
			"`or {}`", loc);
  else if (type_has_defaults (t->elem2))
    {
      fc.push_stmts ();
      Value z = default_value (fc, t->elem2, loc);
      if (z.ok ())
	fc.add (build2 (MODIFY_EXPR, vgt, res, z.t));
      miss = fc.pop_stmts ();
    }
  else
    miss = build2 (MODIFY_EXPR, vgt, res, zero_val (t->elem2).t);
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (NE_EXPR, boolean_type_node, p, null_pointer_node),
		  build2 (MODIFY_EXPR, vgt, res,
			  build_simple_mem_ref (fold_convert
						(build_pointer_type (vgt), p))),
		  miss));
  return Value (res, t->elem2);
}

/* Whether X is the value of a key of a map, which the official compiler passes
   as a `mut` argument also where the map is immutable.  */

static bool
map_value_p (FnCtx &fc, Expr *x)
{
  x = strip_parens (x);
  if (!x || x->kind != E_INDEX)
    return false;
  VType *t = expr_type_quiet (fc, x->a);
  while (t && unalias (t)->kind == TK_PTR)
    t = unalias (t)->elem;
  return t && unalias (t)->kind == TK_MAP;
}

/* Whether the official compiler lets a function, or for METHOD, a method,
   change the place X, V, though it is immutable, as a smart cast narrows it:
   an immutable field of a mutable struct, or what a cast without `mut` of
   other places than variables narrows, but a method only a field that holds
   an interface, or what a reference parameter refers to.  */

static bool
unchecked_cast_p (FnCtx &fc, Expr *x, const Value &v, bool method)
{
  std::string path;
  x = x ? strip_parens (x) : nullptr;
  const SmartCast *c = x && expr_path (x, path) ? fc.find_cast (path)
						: nullptr;
  if (!c || !c->from)
    return false;
  if (v.imm_field)
    return true;
  if (c->says_mut)
    return false;
  if (x->kind == E_IDENT)
    {
      LocalVar *lv = fc.lookup_var (x->name);
      return method && lv && lv->ref_param;
    }
  return !method || (x->kind == E_SELECTOR
		     && unalias (c->from)->kind == TK_IFACE);
}

/* Report an error where the argument A, the place V, of a `mut` parameter is
   immutable.  As with the official compiler, unsafe code may let a function
   change an immutable field, as it may assign to it, and of references only
   the variables are checked, also in unsafe code.  */

static void
check_mut_arg (FnCtx &fc, Expr *a, const Value &v)
{
  if (!v.lvalue || v.is_mut)
    return;
  Expr *x = strip_parens (a);
  if (unalias (v.type)->kind == TK_PTR
      ? x->kind != E_IDENT || translated_code (fc)
      : fc.unsafe_depth > 0 && x->kind == E_SELECTOR)
    return;
  stricter_rule (a->loc, unchecked_cast_p (fc, a, v, false)
			 || map_value_p (fc, a) ? Upstream::none
		 : Upstream::error, "%qs is immutable, it cannot be passed as "
		 "a %<mut%> argument", expr_to_string (a).c_str ());
}

/* Whether the method NAME of the type T changes its receiver.  */

static bool
changes_receiver_p (VType *t, const std::string &name)
{
  while (t && unalias (t)->kind == TK_PTR)
    t = unalias (t)->elem;
  if (!t || is_error (t))
    return true;
  if (FnInfo *m = find_method (t, name, nullptr))
    return m->decl ? m->decl->receiver.is_mut : m->recv_mut;
  VType *u = unalias (t);
  if (u->kind == TK_IFACE)
    {
      int idx = -1;
      return iface_method_slot (u, name, &idx) && idx >= 0
	     && u->iface->methods[idx].is_mut;
    }
  static const char *const changing[] = {
    "clear", "clear_all", "delete", "delete_last", "delete_many", "drop",
    "ensure_cap", "free", "grow_cap", "grow_len", "insert", "move", "pop",
    "pop_left", "prepend", "push", "push_many", "reserve", "reset",
    "reverse_in_place", "set", "set_all", "sort", "sort_with_compare",
    "toggle", "trim", "try_insert", "try_push", "try_put"
  };
  if (u->kind == TK_ARRAY || u->kind == TK_FIXED || u->kind == TK_MAP
      || u->kind == TK_ENUM)
    for (const char *n : changing)
      if (name == n)
	return true;
  return false;
}

/* The place of the value that the map M has for KEY, for reading it, as the
   receiver of a method say: where M has none, that of a default value, which
   M does not get, as with the official compiler.  */

Value
map_read_place (FnCtx &fc, Value m, Value key, location_t loc)
{
  VType *t = unalias (m.type);
  tree vt = build_pointer_type (gcc_type (t->elem2));
  tree p = fc.tmp (vt);
  tree kp = map_key_ptr (fc, key, t->elem);
  fc.add (build2 (MODIFY_EXPR, vt, p,
		  fold_convert (vt, build_call_n (rt ("__v_map_get"), 2, m.t,
						  kp))));
  fc.push_stmts ();
  std::string null_field;
  if (!flag_v_issue_compatible && fc.unsafe_depth == 0
      && unalias (t->elem2)->kind != TK_FN
      && null_in_zero (t->elem2, &null_field, false))
    fc.add (build_panic ("the map has no such key, and the zero value of its "
			 "values has null references: handle it with "
			 "`or {}`", loc));
  else
    {
      /* On the heap, as the method may keep the reference.  */
      Value z = type_has_defaults (t->elem2)
		? default_value (fc, t->elem2, loc) : zero_val (t->elem2);
      if (z.ok ())
	fc.add (build2 (MODIFY_EXPR, vt, p,
			fold_convert (vt, heap_box (fc, z).t)));
    }
  tree miss = fc.pop_stmts ();
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (EQ_EXPR, boolean_type_node, p, build_zero_cst (vt)),
		  miss, build_empty_stmt (loc)));
  Value r (build_simple_mem_ref (p), t->elem2);
  r.lvalue = true;
  r.is_mut = m.is_mut || !m.lvalue;
  return r;
}

Value
map_lvalue (FnCtx &fc, Value m, Value key, location_t loc)
{
  VType *t = unalias (m.type);
  /* The values are as mutable as the map, or may change where nothing else
     has it.  */
  bool is_mut = m.is_mut || !m.lvalue;
  tree kp = map_key_ptr (fc, key, t->elem);
  /* A missing key gets a value of zeros, as with the official compiler, for
     `m[k].n = 5' say, but in safe code none that holds a null reference.  */
  std::string null_field;
  if (!flag_v_issue_compatible && fc.unsafe_depth == 0
      && null_in_zero (t->elem2, &null_field, true))
    {
      tree vt = build_pointer_type (gcc_type (t->elem2));
      tree q = save_to_tmp (fc, fold_convert (vt, build_call_n
						    (rt ("__v_map_get"), 2,
						     m.t, kp)));
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (EQ_EXPR, boolean_type_node, q,
			      build_zero_cst (vt)),
		      build_panic ("the map has no such key, and the zero "
				   "value of its values has null references: "
				   "set the whole value first", loc),
		      build_empty_stmt (loc)));
      Value r (build_simple_mem_ref (q), t->elem2);
      r.lvalue = true;
      r.is_mut = is_mut;
      return r;
    }
  tree mp = addr_of (fc, m);
  tree p = build_call_n (rt ("__v_map_get_or_insert"), 5,
			 fold_convert (build_pointer_type (ptr_type_node), mp),
			 kp, elem_size_tree (t->elem),
			 elem_size_tree (t->elem2),
			 build_int_cst (integer_type_node,
					unalias (t->elem)->kind == TK_STRING));
  tree vgt = gcc_type (t->elem2);
  p = save_to_tmp (fc, p);
  Value r (build_simple_mem_ref (fold_convert (build_pointer_type (vgt), p)),
	   t->elem2);
  r.lvalue = true;
  r.is_mut = is_mut;
  return r;
}

/* ---------------------------------------------------------------------
   Arrays.  */

Value
array_push (FnCtx &fc, Value arr, Value elem, location_t loc, bool many)
{
  VType *at = unalias (arr.type);
  VType *et = at->elem;
  tree addr = addr_of (fc, arr);
  if (many)
    {
      Value src = elem;
      VType *st = unalias (src.type);
      if (st->kind != TK_ARRAY)
	{
	  error_at (loc, "cannot append %qs to %qs", src.type->name.c_str (),
		    arr.type->name.c_str ());
	  return error_value ();
	}
      if (unalias (st->elem) != unalias (et))
	{
	  /* Convert element by element (e.g. into interfaces).  */
	  tree s = save_to_tmp (fc, src.t);
	  tree idx = fc.tmp (v_int_type ());
	  fc.add (build2 (MODIFY_EXPR, v_int_type (), idx, isize_cst (0)));
	  tree top = local_label (fc), brk = local_label (fc);
	  fc.add (build1 (LABEL_EXPR, void_type_node, top));
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (GE_EXPR, boolean_type_node, idx,
				  arr_field (s, "len")),
			  build1 (GOTO_EXPR, void_type_node, brk),
			  build_empty_stmt (loc)));
	  Value el = index_array (fc, Value (s, src.type), Value (idx, bt.int_),
				  loc, false);
	  /* A fixed array element is copied to an array of its elements.  */
	  Value c = convert_to (fc, el, et, loc,
				unalias (st->elem)->kind == TK_FIXED
				? "append" : nullptr);
	  if (!c.ok ())
	    return error_value ();
	  tree tmp = addressable_tmp (fc, c.t);
	  fc.add (build_call_n (rt ("__v_array_push"), 3, addr,
				build_fold_addr_expr (tmp),
				elem_size_tree (et)));
	  fc.add (build2 (MODIFY_EXPR, v_int_type (), idx,
			  build2 (PLUS_EXPR, v_int_type (), idx,
				  isize_cst (1))));
	  fc.add (build1 (GOTO_EXPR, void_type_node, top));
	  fc.add (build1 (LABEL_EXPR, void_type_node, brk));
	  return Value (build_empty_stmt (loc), bt.void_);
	}
      tree s = save_to_tmp (fc, src.t);
      return Value (build_call_n (rt ("__v_array_push_many"), 4, addr,
				  arr_field (s, "data"), arr_field (s, "len"),
				  elem_size_tree (et)), bt.void_);
    }
  Value c = convert_to (fc, elem, et, loc, "append");
  if (!c.ok ())
    return error_value ();
  tree tmp = addressable_tmp (fc, c.t);
  return Value (build_call_n (rt ("__v_array_push"), 3, addr,
			      build_fold_addr_expr (tmp), elem_size_tree (et)),
		bt.void_);
}

/* Emit a loop over the elements of array/fixed array ARR (already
   stabilized).  BODY is called with the element lvalue and the index.  */

void
for_each (FnCtx &fc, Value arr, location_t loc,
	  std::function<void (Value, tree, tree)> body)
{
  VType *at = unalias (arr.type);
  tree idx = fc.tmp (v_int_type ());
  fc.add (build2 (MODIFY_EXPR, v_int_type (), idx, isize_cst (0)));
  tree top = local_label (fc), brk = local_label (fc);
  tree len = at->kind == TK_FIXED ? isize_cst (at->len)
				  : arr_field (arr.t, "len");
  fc.add (build1 (LABEL_EXPR, void_type_node, top));
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (GE_EXPR, boolean_type_node, idx, len),
		  build1 (GOTO_EXPR, void_type_node, brk),
		  build_empty_stmt (loc)));
  Value el;
  if (at->kind == TK_FIXED)
    {
      el = Value (build4 (ARRAY_REF, gcc_type (at->elem), arr.t, idx,
			  NULL_TREE, NULL_TREE), at->elem);
      el.lvalue = true;
      el.is_mut = arr.is_mut;
    }
  else
    el = index_array (fc, arr, Value (idx, bt.int_), loc, false);
  body (el, idx, brk);
  fc.add (build2 (MODIFY_EXPR, v_int_type (), idx,
		  build2 (PLUS_EXPR, v_int_type (), idx, isize_cst (1))));
  fc.add (build1 (GOTO_EXPR, void_type_node, top));
  fc.add (build1 (LABEL_EXPR, void_type_node, brk));
}

static Value
stable_array (FnCtx &fc, Value arr)
{
  if (unalias (arr.type)->kind == TK_FIXED)
    {
      if (!arr.lvalue)
	{
	  tree t = addressable_tmp (fc, arr.t);
	  Value r (t, arr.type);
	  r.lvalue = true;
	  return r;
	}
      return arr;
    }
  tree t = save_to_tmp (fc, arr.t);
  Value r (t, arr.type);
  r.lvalue = true;
  r.is_mut = arr.is_mut;
  return r;
}

Value
array_to_ifaces (FnCtx &fc, Value v, VType *to, location_t loc)
{
  VType *ie = unalias (to)->elem;
  Value a = stable_array (fc, v);
  VType *at = unalias (a.type);
  tree len = at->kind == TK_FIXED ? isize_cst (at->len)
				  : arr_field (a.t, "len");
  tree res = fc.tmp (gcc_type (to));
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
		  build_call_n (rt ("__v_array_new"), 4, isize_cst (0), len,
				elem_size_tree (ie),
				build_int_cst (integer_type_node, 0))));
  bool ok = true;
  for_each (fc, a, loc, [&] (Value el, tree, tree) {
    Value c = unalias (ie)->kind == TK_IFACE ? to_iface (fc, el, ie, loc)
	      : convert_to (fc, el, ie, loc);
    if (!c.ok ())
      {
	ok = false;
	return;
      }
    Value rv (res, to);
    rv.lvalue = true;
    rv.is_mut = true;
    Value p = array_push (fc, rv, c, loc, false);
    if (p.ok ())
      fc.add (p.t);
  });
  if (!ok)
    return error_value ();
  return Value (res, to);
}

Value
array_contains (FnCtx &fc, Value arr, Value elem, location_t loc)
{
  Value a = stable_array (fc, arr);
  tree found = fc.tmp (boolean_type_node);
  fc.add (build2 (MODIFY_EXPR, boolean_type_node, found, boolean_false_node));
  Value x (save_to_tmp (fc, elem.t), elem.type);
  for_each (fc, a, loc, [&] (Value el, tree, tree brk) {
    Value eq = build_eq (fc, el, x, loc, false);
    if (!eq.ok ())
      return;
    tree then_t = alloc_stmt_list ();
    append_to_statement_list_force
      (build2 (MODIFY_EXPR, boolean_type_node, found, boolean_true_node),
       &then_t);
    append_to_statement_list_force (build1 (GOTO_EXPR, void_type_node, brk),
				    &then_t);
    fc.add (build3 (COND_EXPR, void_type_node, eq.t, then_t,
		    build_empty_stmt (loc)));
  });
  return Value (found, bt.bool_);
}

/* ---------------------------------------------------------------------
   Interfaces.  */

Value
call_iface_method (FnCtx &fc, Value obj, const std::string &name,
		   std::vector<Value> args, location_t loc)
{
  before_vinit_check_indirect (fc, loc, "a method of an interface");
  VType *it = unalias (obj.type);
  resolve_iface (it);
  int idx = -1;
  tree slot = iface_method_slot (it, name, &idx);
  if (!slot || idx < 0)
    {
      /* As for the other types without one.  */
      if (name == "free" && args.empty ())
	return Value (build_empty_stmt (loc), bt.void_);
      error_at (loc, "interface %qs has no method %qs", obj.type->name.c_str (),
		name.c_str ());
      return error_value ();
    }
  const IfaceMethod &m = it->iface->methods[idx];
  tree o = obj.lvalue && !TREE_SIDE_EFFECTS (obj.t) ? obj.t
						     : save_to_tmp (fc, obj.t);
  /* An interface value that holds nothing has no methods: as with the
     official compiler, calling one panics.  */
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (EQ_EXPR, boolean_type_node,
			  fold_convert (ptr_type_node, component (o, "_itab")),
			  null_pointer_node),
		  build_panic ("interface method " + obj.type->name + "."
			       + name + " not implemented", loc),
		  build_empty_stmt (loc)));
  tree itab = fold_convert (build_pointer_type (itab_type (it)),
			    component (o, "_itab"));
  tree methods = component (build_simple_mem_ref (itab), "methods");
  tree fptr = build4 (ARRAY_REF, ptr_type_node, methods, size_int (idx),
		      NULL_TREE, NULL_TREE);
  /* Build the function type: (void *self, params...) -> ret.  */
  tree ptypes = NULL_TREE;
  std::vector<tree> pts;
  pts.push_back (ptr_type_node);
  for (size_t i = 0; i < m.params.size (); i++)
    {
      tree pt = gcc_type (m.params[i]);
      if (m.param_mut[i])
	pt = build_pointer_type (pt);
      pts.push_back (pt);
    }
  for (size_t i = pts.size (); i-- > 0;)
    ptypes = tree_cons (NULL_TREE, pts[i], ptypes);
  tree ft = build_function_type (gcc_type (m.ret),
				 chainon (ptypes, void_list_node));
  tree fp = fold_convert (build_pointer_type (ft), fptr);
  vec<tree, va_gc> *av = NULL;
  vec_safe_push (av, component (o, "_object"));
  if (args.size () != m.params.size () && !m.variadic)
    {
      error_at (loc, "method %qs expects %u arguments, got %u", name.c_str (),
		(unsigned) m.params.size (), (unsigned) args.size ());
      return error_value ();
    }
  for (size_t i = 0; i < m.params.size () && i < args.size (); i++)
    {
      if (m.param_mut[i])
	{
	  /* A reference to a value of the parameter's type is passed as it
	     is, as to other functions.  */
	  VType *at = unalias (args[i].type);
	  if (args[i].mut_opt)
	    vec_safe_push (av, fold_convert (build_pointer_type
					       (gcc_type (m.params[i])),
					     args[i].mut_opt));
	  else if (at->kind == TK_PTR
		   && unalias (at->elem) == unalias (m.params[i]))
	    vec_safe_push (av, args[i].t);
	  else if (unalias (m.params[i])->kind == TK_IFACE
		   && at->kind != TK_IFACE)
	    {
	      /* As for other functions, an interface value that refers to
		 the argument, which the method changes.  */
	      Value v = args[i];
	      if (at->kind != TK_PTR && at->kind != TK_VOIDPTR)
		v = Value (addr_of (fc, v), ptr_to (v.type));
	      Value c = convert_to (fc, v, m.params[i], loc, "argument");
	      if (!c.ok ())
		return error_value ();
	      vec_safe_push (av, heap_box (fc, c).t);
	    }
	  else if (at != unalias (m.params[i])
		   && !type_has_generic (m.params[i]))
	    {
	      error_at (loc, "cannot use %qs as %<mut %s%> argument of %qs",
			args[i].type->name.c_str (),
			m.params[i]->name.c_str (), name.c_str ());
	      return error_value ();
	    }
	  else
	    vec_safe_push (av, addr_of (fc, args[i]));
	  continue;
	}
      /* A type that is not known here may implement the method, and keep
	 what it gets a reference to.  */
      bool saved_kept = fc.arg_kept;
      fc.arg_kept = true;
      Value c = convert_to (fc, args[i], m.params[i], loc, "argument");
      fc.arg_kept = saved_kept;
      if (!c.ok ())
	return error_value ();
      vec_safe_push (av, c.t);
    }
  tree call = build_call_vec_v (fp, av);
  return Value (call, m.ret);
}

/* ---------------------------------------------------------------------
   Calls.  */

/* Unify a parameter type containing generic placeholders with an
   argument type.  */

void
unify (VType *param, VType *arg, std::map<std::string, VType *> &out)
{
  if (!param || !arg)
    return;
  if (param->kind == TK_GENERIC)
    {
      if (!out.count (param->name))
	{
	  VType *a = arg;
	  if (a->kind == TK_INT_LIT)
	    a = bt.int_;
	  else if (a->kind == TK_FLOAT_LIT)
	    a = bt.f64;
	  out[param->name] = a;
	}
      return;
    }
  VType *ua = arg;
  if (param->kind != TK_ALIAS)
    ua = unalias (arg);
  switch (param->kind)
    {
    case TK_PTR: case TK_ARRAY: case TK_FIXED: case TK_OPTION:
    case TK_RESULT: case TK_CHAN: case TK_THREAD: case TK_SHARED:
      if (ua->kind == param->kind)
	unify (param->elem, ua->elem, out);
      /* A fixed array passes for an array of its elements.  */
      else if (param->kind == TK_ARRAY && ua->kind == TK_FIXED)
	unify (param->elem, ua->elem, out);
      else if (param->kind == TK_PTR)
	unify (param->elem, ua, out);
      else if (param->kind == TK_OPTION || param->kind == TK_RESULT)
	unify (param->elem, ua, out);
      break;
    case TK_MAP:
      if (ua->kind == TK_MAP)
	{
	  unify (param->elem, ua->elem, out);
	  unify (param->elem2, ua->elem2, out);
	}
      break;
    case TK_FN:
      if (ua->kind == TK_FN && ua->params.size () == param->params.size ())
	{
	  for (size_t i = 0; i < param->params.size (); i++)
	    unify (param->params[i], ua->params[i], out);
	  unify (param->ret, ua->ret, out);
	}
      break;
    case TK_TUPLE:
      if (ua->kind == TK_TUPLE && ua->elems.size () == param->elems.size ())
	for (size_t i = 0; i < param->elems.size (); i++)
	  unify (param->elems[i], ua->elems[i], out);
      break;
    case TK_STRUCT: case TK_SUM: case TK_IFACE: case TK_ALIAS:
      /* A reference to an instance, as `mut` arguments may be, gives the
	 instance's type arguments too.  */
      if (param->generic_of && ua->kind == TK_PTR
	  && unalias (ua->elem)->generic_of == param->generic_of)
	ua = unalias (ua->elem);
      if (param->generic_of && ua->generic_of == param->generic_of)
	for (size_t i = 0; i < param->elems.size () && i < ua->elems.size ();
	     i++)
	  unify (param->elems[i], ua->elems[i], out);
      /* A value of a type that implements a generic interface, as an
	 `Animal[int]` with `get() int` given for a `Gettable[T]` of
	 `get() T`: what the signatures of its methods give, as with the
	 official compiler.  */
      else if (param->kind == TK_IFACE && param->generic_of && param->iface
	       && unalias (ua)->kind != TK_IFACE)
	{
	  VType *ut = unalias (ua);
	  while (ut->kind == TK_PTR)
	    ut = unalias (ut->elem);
	  resolve_iface (param);
	  for (const IfaceMethod &im : param->iface->methods)
	    if (FnInfo *m = find_method (ut, im.name, nullptr))
	      {
		resolve_fn (m);
		for (size_t i = 0; i < im.params.size () && i < m->params.size ();
		     i++)
		  unify (im.params[i], m->params[i], out);
		if (im.ret && m->ret)
		  unify (im.ret, m->ret, out);
	      }
	}
      /* A variant of a generic sum, as `Node[f64]` given for a `Chain[T]`
	 of `Node[T] | Empty`, gives the arguments of its own.  */
      else if (param->kind == TK_SUM && param->generic_of && ua->generic_of)
	for (VType *v : sum_variants (param))
	  if (v && v->generic_of == ua->generic_of)
	    {
	      unify (v, ua, out);
	      break;
	    }
      /* Or a value of a variant that mentions type parameters, as a
	 string or a `fn () string` given for a `Demo[T]` of `T | fn () T`:
	 the arguments that the variant gives for it, as with the official
	 compiler; that of the same kind first, then a bare `T`.  */
      if (param->kind == TK_SUM && param->generic_of
	  && ua->generic_of != param->generic_of
	  && unalias (ua)->kind != TK_SUM)
	{
	  VType *pick = nullptr;
	  for (VType *v : sum_variants (param))
	    if (v && v->kind != TK_GENERIC && unalias (v)->kind == TK_FN
		&& unalias (ua)->kind == TK_FN)
	      {
		pick = v;
		break;
	      }
	  if (!pick)
	    for (VType *v : sum_variants (param))
	      if (v && v->kind == TK_GENERIC)
		{
		  pick = v;
		  break;
		}
	  if (pick)
	    unify (pick, ua, out);
	}
      break;
    default:
      break;
    }
}

/* The function type of A, a function literal or a lambda passed where
   the function type WANT is expected, whose parameter types the other
   arguments settled: what the type parameters of WANT can be inferred
   from, or null.  */

static VType *
fn_arg_type (FnCtx &fc, Expr *a, VType *want)
{
  if (a->kind == E_FN_LIT)
    {
      FnDecl *fd = a->fn;
      /* The type parameters of a generic literal stand for what the
	 function it is written in has them stand for.  */
      std::map<std::string, VType *> saved = fc.subst;
      if (!fd->generic_params.empty ())
	{
	  std::map<std::string, VType *> binds;
	  diagnostics::buffer quiet (*global_dc);
	  diagnostics::buffer *sd = global_dc->get_diagnostic_buffer ();
	  global_dc->set_diagnostic_buffer (&quiet);
	  bool ok = bind_fn_lit_generics (fc, fd, want, a->loc, binds);
	  global_dc->clear_diagnostic_buffer (quiet);
	  global_dc->set_diagnostic_buffer (sd);
	  if (!ok)
	    return nullptr;
	  for (auto &b : binds)
	    fc.subst[b.first] = b.second;
	}
      std::vector<VType *> ps;
      std::vector<bool> pm;
      for (auto &p : fd->sig.params)
	{
	  VType *t = fc.resolve (p.type);
	  if (p.is_variadic)
	    t = array_of (t);
	  ps.push_back (p.is_shared && !is_error (t) ? shared_of (t) : t);
	  pm.push_back (p.is_mut);
	}
      VType *r = fd->sig.ret ? fc.resolve (fd->sig.ret) : bt.void_;
      fc.subst = saved;
      return fn_type (ps, pm, r, false, false);
    }
  if (a->kind != E_LAMBDA || a->names.size () != want->params.size ())
    return nullptr;
  for (auto *p : want->params)
    if (type_has_generic (p))
      return nullptr;
  /* The type of the body, with the parameters declared: only looked
     at, what is wrong with it is reported when it is lowered for good.  */
  diagnostics::buffer quiet (*global_dc);
  diagnostics::buffer *saved = global_dc->get_diagnostic_buffer ();
  global_dc->set_diagnostic_buffer (&quiet);
  fc.push_stmts ();
  fc.push_scope ();
  for (size_t i = 0; i < a->names.size (); i++)
    {
      tree var = build_decl (a->loc, VAR_DECL, NULL_TREE,
			     gcc_type (want->params[i]));
      LocalVar *lv = fc.declare (a->names[i], want->params[i], var,
				 i < want->param_mut.size ()
				 && want->param_mut[i], a->loc);
      if (lv)
	lv->implicit = true;
    }
  bool saved_discard = fc.discard;
  fc.discard = true;
  Value v = lower_expr (fc, a->a);
  fc.discard = saved_discard;
  fc.pop_scope ();
  fc.pop_stmts ();
  global_dc->clear_diagnostic_buffer (quiet);
  global_dc->set_diagnostic_buffer (saved);
  if (!v.ok () || is_error (v.type))
    return nullptr;
  return fn_type (want->params, want->param_mut, v.type, false, false);
}

/* The parameter types of F as seen before instantiation.  */

static std::vector<VType *>
generic_param_types (FnInfo *f)
{
  resolve_fn (f);
  return f->params;
}

static bool
is_type_name_expr (FnCtx &fc, Expr *e, VType **t)
{
  if (e->kind == E_TYPE)
    {
      *t = fc.resolve (e->type);
      return true;
    }
  return is_type_expr (fc, e, t);
}

/* Whether E is a conversion T(x) rather than a call.  */

/* The method NAME with a body of an interface that the interface IFACE
   embeds, directly or not, which is *OWNER.  */

static FnInfo *
embedded_iface_method (VType *iface, const std::string &name, VType **owner)
{
  resolve_iface (iface);
  for (VType *emb : iface->iface->embeds)
    {
      VType *ue = unalias (emb);
      if (FnInfo *m = find_method (ue, name, nullptr))
	if (m->decl && m->decl->body)
	  {
	    *owner = ue;
	    return m;
	  }
      if (FnInfo *m = embedded_iface_method (ue, name, owner))
	return m;
    }
  return nullptr;
}

/* The named variant NAME of the sum type T, made with the payload of the
   call E, as in Expr.Count(3), if T has one; *HANDLED says if it has.  */

static Value
named_variant_call (FnCtx &fc, VType *t, const std::string &name, Expr *e,
		    location_t loc, bool *handled)
{
  VType *u = unalias (t);
  const std::vector<std::string> &names = sum_variant_names (u);
  for (size_t i = 0; i < names.size (); i++)
    if (names[i] == name)
      {
	*handled = true;
	VType *vt = sum_variants (u)[i];
	if (!vt || unalias (vt)->kind == TK_VOID)
	  {
	    error_at (loc, "variant %qs has no payload", name.c_str ());
	    return error_value ();
	  }
	if (e->args.size () != 1)
	  {
	    error_at (loc, "variant %qs takes one value", name.c_str ());
	    return error_value ();
	  }
	Value v = lower_expr (fc, e->args[0], vt);
	v = convert_to (fc, v, vt, e->args[0]->loc);
	if (!v.ok ())
	  return v;
	return make_sum (t, (int) i, v.t);
      }
  *handled = false;
  return Value ();
}

static bool
cast_call_p (FnCtx &fc, Expr *e)
{
  VType *t = nullptr;
  /* The type arguments of a call, f[T](x) or Type[T](x), are those of its
     callee.  */
  if (e->kind == E_CALL && e->a && !e->targs.empty () && e->a->targs.empty ()
      && (e->a->kind == E_IDENT || e->a->kind == E_SELECTOR))
    e->a->targs = e->targs;
  return (e->kind == E_CALL && e->a
	  && !(e->a->kind == E_IDENT && fc.lookup_var (e->a->name))
	  && is_type_name_expr (fc, e->a, &t) && t && !is_error (t));
}

/* `&` expressions that only lend storage to a call: V lets these take
   the address of a local fixed array outside unsafe code.  They are the
   call's arguments, seen through parentheses, conversions, the operators
   + - == != < > <= >=, and the values of `if` and `match` branches.  */

static std::set<Expr *> call_borrowed_addrs;

static void mark_call_borrow (FnCtx &fc, Expr *e);

static void
mark_call_borrow_tail (FnCtx &fc, Block *b)
{
  if (b && !b->stmts.empty () && b->stmts.back ()->kind == S_EXPR)
    mark_call_borrow (fc, b->stmts.back ()->expr);
}

static void
mark_call_borrow (FnCtx &fc, Expr *e)
{
  if (!e)
    return;
  switch (e->kind)
    {
    case E_PREFIX:
      if (e->op == T_AMP)
	call_borrowed_addrs.insert (e);
      break;
    case E_PAREN:
      mark_call_borrow (fc, e->a);
      break;
    case E_INFIX:
      if (e->op == T_PLUS || e->op == T_MINUS || e->op == T_EQ
	  || e->op == T_NE || e->op == T_LT || e->op == T_GT
	  || e->op == T_LE || e->op == T_GE)
	{
	  mark_call_borrow (fc, e->a);
	  mark_call_borrow (fc, e->b);
	}
      break;
    case E_CALL:
      if (e->args.size () == 1 && cast_call_p (fc, e))
	mark_call_borrow (fc, e->args[0]);
      break;
    case E_IF:
      for (auto &br : e->ifs)
	mark_call_borrow_tail (fc, br.body);
      break;
    case E_MATCH:
      for (auto &br : e->matches)
	mark_call_borrow_tail (fc, br.body);
      break;
    default:
      break;
    }
}

bool
call_borrowed_addr_p (Expr *e)
{
  return call_borrowed_addrs.count (e) != 0;
}

/* Whether evaluating the argument E may change what earlier arguments
   read: calls, increments, receives and the like.  */

static bool
arg_may_change_state (Expr *e)
{
  if (!e)
    return false;
  switch (e->kind)
    {
    case E_CALL:
      {
	Expr *c = e->a;
	while (c && c->kind == E_PAREN)
	  c = c->a;
	/* But conversions.  */
	if (!c || c->kind != E_TYPE)
	  return true;
	break;
      }
    case E_POSTFIX: case E_SELECT: case E_SPAWN: case E_LOCK:
    case E_COMPTIME_CALL: case E_DUMP:
      return true;
    case E_PREFIX:
      if (e->op == T_ARROW)
	return true;
      break;
    case E_FN_LIT: case E_LAMBDA: case E_TYPEOF: case E_SIZEOF:
    case E_OFFSETOF: case E_ISREFTYPE: case E_TYPE:
      return false;
    default:
      break;
    }
  if (e->block || !e->ifs.empty () || !e->matches.empty ())
    return true;
  if (arg_may_change_state (e->a) || arg_may_change_state (e->b)
      || arg_may_change_state (e->c))
    return true;
  for (Expr *x : e->args)
    if (arg_may_change_state (x))
      return true;
  return false;
}

/* The arguments in AV from FROM on as values evaluated now, before the
   later ones: V evaluates arguments from left to right.  Those that have
   side effects, and with ALL, those that read what the later arguments
   may change.  */

static void
capture_args (FnCtx &fc, vec<tree, va_gc> *av, size_t &from, bool all)
{
  size_t n = vec_safe_length (av);
  for (; from < n; from++)
    {
      tree &t = (*av)[from];
      if (fc.discard || t == error_mark_node || TREE_CONSTANT (t)
	  || VOID_TYPE_P (TREE_TYPE (t)) || (!all && !TREE_SIDE_EFFECTS (t)))
	continue;
      /* Addresses of variables stay what they are: a later argument may
	 change a variable, even one whose address no one takes yet, but
	 not where it is.  */
      if (TREE_CODE (t) == ADDR_EXPR && DECL_P (TREE_OPERAND (t, 0)))
	continue;
      tree v = fc.tmp (TREE_TYPE (t));
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (v), v, t));
      t = v;
    }
}

/* Whether any of ARGS from FROM on may change what earlier ones read.  */

static bool
later_args_change_state (std::vector<Expr *> &args, size_t from)
{
  for (size_t k = from; k < args.size (); k++)
    if (arg_may_change_state (args[k]))
      return true;
  return false;
}

/* Whether values of type T have a fixed array in them.  */

static bool
holds_fixed_array (VType *t, int depth = 0)
{
  VType *u = t ? unalias (t) : nullptr;
  if (!u || depth > 8)
    return false;
  if (u->kind == TK_OPTION)
    return holds_fixed_array (u->elem, depth + 1);
  if (u->kind == TK_STRUCT && u->st)
    {
      resolve_struct (u);
      for (auto &fi : u->st->fields)
	if (holds_fixed_array (fi.type, depth + 1))
	  return true;
    }
  return u->kind == TK_FIXED;
}

/* What to pass for the `mut` argument A to a parameter of the option type
   PT, which the function may keep, as KEPT tells: as with the official
   compiler, an option that refers to the value that A is, or is a reference
   to, or that the option A holds.  Return null after an error.  */

static tree
mut_option_arg (FnCtx &fc, Expr *a, VType *pt, bool kept)
{
  VType *ot = unalias (pt), *et = ot->elem, *eu = unalias (et);
  Expr *ax = strip_parens (a);
  auto option_p = [&] (VType *t) {
    VType *u = unalias (t);
    return u == ot || (u->kind == TK_OPTION && u->elem
		       && unalias (u->elem) == eu);
  };
  auto refer = [&] (tree value, tree home) {
    return mut_opt_address (fc, pt, value, home, kept);
  };
  bool amp = ax->kind == E_PREFIX && ax->op == T_AMP;
  bool temp = amp || ax->kind == E_ARRAY_LIT || ax->kind == E_ARRAY_INIT
	      || ax->kind == E_MAP_LIT || ax->kind == E_STRUCT_INIT
	      || ax->kind == E_UNSAFE
	      || (ax->kind == E_CALL && !first_last_call (ax));
  Value v;
  if (temp)
    v = lower_expr (fc, ax, amp ? et : pt);
  else
    {
      /* The option itself, where a condition narrows it.  */
      std::string path;
      const SmartCast *sc = expr_path (a, path) ? fc.find_cast (path)
						: nullptr;
      std::string saved = fc.uncast_path;
      if (sc && option_p (sc->from))
	fc.uncast_path = path;
      v = is_slice_expr (a) ? lower_slice_view (fc, a) : lower_lvalue (fc, a);
      fc.uncast_path = saved;
    }
  if (!v.ok ())
    return NULL_TREE;
  /* A parameter of the kind passes on what it refers to.  */
  if (v.mut_opt && option_p (v.type))
    return fold_convert (build_pointer_type (gcc_type (pt)), v.mut_opt);
  if (v.mut_opt)
    {
      error_at (a->loc, "cannot use %qs as %<mut %s%> argument",
		v.type->name.c_str (), pt->name.c_str ());
      return NULL_TREE;
    }
  VType *vu = unalias (v.type);
  if (vu->kind == TK_PTR && vu->elem && option_p (vu->elem))
    return refer (NULL_TREE, v.t);
  if (vu->kind == TK_PTR && vu->elem && unalias (vu->elem) == eu)
    return refer (v.t, NULL_TREE);
  if (temp)
    {
      if (option_p (v.type))
	return refer (NULL_TREE, heap_box (fc, v).t);
      Value c = convert_to (fc, v, et, a->loc, "argument");
      return c.ok () ? refer (heap_box (fc, c).t, NULL_TREE) : NULL_TREE;
    }
  if (!v.lvalue)
    {
      error_at (a->loc, "%<mut%> arguments must be variables");
      return NULL_TREE;
    }
  if (!v.is_mut)
    error_at (a->loc, "%qs is immutable, it cannot be passed as a %<mut%> "
	      "argument", expr_to_string (a).c_str ());
  tree addr = save_to_tmp (fc, addr_of (fc, v));
  if (option_p (v.type))
    return refer (NULL_TREE, addr);
  if (vu == eu)
    return refer (addr, NULL_TREE);
  /* A value for an option of a reference to one.  */
  if (eu->kind == TK_PTR && eu->elem && unalias (eu->elem) == vu)
    return refer (heap_box (fc, Value (fold_convert (gcc_type (et), addr),
				       et)).t, NULL_TREE);
  /* An interface value that refers to the argument.  */
  if (eu->kind == TK_IFACE && vu->kind != TK_IFACE)
    {
      Value r = vu->kind == TK_PTR || vu->kind == TK_VOIDPTR ? v
		: Value (addr, ptr_to (v.type));
      Value c = convert_to (fc, r, et, a->loc, "argument");
      return c.ok () ? refer (heap_box (fc, c).t, NULL_TREE) : NULL_TREE;
    }
  error_at (a->loc, "cannot use %qs as %<mut %s%> argument",
	    v.type->name.c_str (), pt->name.c_str ());
  return NULL_TREE;
}

/* As V's documentation has it, a V function, FN of the type FT, that is
   given by its name to a callback parameter of a C function is called by C
   with the ints of C: the function that C calls, which extends the ones
   that it gets and calls FN.  */

static tree
c_callback_thunk (tree fn, VType *ft)
{
  static std::map<tree, tree> known;
  static int counter;
  auto c_int = [] (VType *t) {
    return t && unalias (t) == bt.int_;
  };
  bool needed = c_int (ft->ret);
  for (size_t i = 0; i < ft->params.size (); i++)
    if (c_int (ft->params[i])
	&& !(i < ft->param_mut.size () && ft->param_mut[i]))
      needed = true;
  if (!needed || TYPE_PRECISION (gcc_type (bt.int_)) == 32)
    return fn;
  tree &thunk = known[fn];
  if (thunk)
    return thunk;
  tree from = TREE_TYPE (fn);
  tree narrow = gcc_type (bt.i32);
  tree ret = c_int (ft->ret) ? narrow : TREE_TYPE (from);
  std::vector<tree> types;
  size_t i = 0;
  for (tree a = TYPE_ARG_TYPES (from); a && TREE_VALUE (a) != void_type_node;
       a = TREE_CHAIN (a), i++)
    types.push_back (i < ft->params.size () && c_int (ft->params[i])
		     && !(i < ft->param_mut.size () && ft->param_mut[i])
		     ? narrow : TREE_VALUE (a));
  thunk = new_function ("__v_c_callback_" + std::to_string (++counter),
			build_function_type_array (ret, types.size (),
						   types.data ()),
			false, false);
  tree decl = thunk;
  queue_job ([=] () {
    current_function_decl = decl;
    allocate_struct_function (decl, false);
    tree parms = NULL_TREE, *next = &parms;
    vec<tree, va_gc> *av = NULL;
    tree at = TYPE_ARG_TYPES (from);
    for (tree pt : types)
      {
	tree p = build_decl (UNKNOWN_LOCATION, PARM_DECL, NULL_TREE, pt);
	DECL_ARG_TYPE (p) = pt;
	DECL_CONTEXT (p) = decl;
	*next = p;
	next = &DECL_CHAIN (p);
	vec_safe_push (av, fold_convert (TREE_VALUE (at), p));
	at = TREE_CHAIN (at);
      }
    DECL_ARGUMENTS (decl) = parms;
    tree call = build_call_expr_loc_vec (UNKNOWN_LOCATION, fn, av);
    tree body = alloc_stmt_list ();
    if (VOID_TYPE_P (ret))
      append_to_statement_list_force (call, &body);
    else
      append_to_statement_list_force
	(build1 (RETURN_EXPR, void_type_node,
		 build2 (INIT_EXPR, ret, DECL_RESULT (decl),
			 fold_convert (ret, call))), &body);
    std::vector<tree> vars;
    finish_function (decl, body, vars);
  });
  return thunk;
}

/* V, an argument for the callback parameter of the type PT of a C function,
   as C calls it.  */

static Value
c_callback (Value v, VType *pt)
{
  VType *f = unalias (v.type), *t = unalias (pt);
  if (f->kind != TK_FN || t->kind != TK_FN || f->c_variadic || f->variadic)
    return v;
  tree fn = v.t;
  STRIP_NOPS (fn);
  if (TREE_CODE (fn) != ADDR_EXPR
      || TREE_CODE (TREE_OPERAND (fn, 0)) != FUNCTION_DECL)
    return v;
  fn = TREE_OPERAND (fn, 0);
  Value r = v;
  /* The ints of a C function are those of C already.  */
  Expr *x = v.src ? strip_parens (v.src) : nullptr;
  if (!(x && x->kind == E_SELECTOR && x->a && x->a->kind == E_IDENT
	&& x->a->name == "C"))
    r.t = build_fold_addr_expr (c_callback_thunk (fn, f));
  /* As with the official compiler, the result may be declared an int or an
     i32, which are the same to C, but the parameters are as declared.  */
  auto c_int = [] (VType *a) {
    return a && (unalias (a) == bt.int_ || unalias (a) == bt.i32);
  };
  bool alike = f->params.size () == t->params.size ();
  for (size_t i = 0; alike && i < f->params.size (); i++)
    alike = (is_integer (unalias (f->params[i]))
	     == is_integer (unalias (t->params[i])))
	    && (!is_integer (unalias (f->params[i]))
		|| unalias (f->params[i]) == unalias (t->params[i]));
  if (alike && c_int (f->ret) && c_int (t->ret))
    r.type = fn_type (f->params, f->param_mut, t->ret, false, false);
  r.t = fold_convert (gcc_type (r.type), r.t);
  return r;
}

/* Lower the arguments of a call to F, appending them to AV.  */

static bool
lower_args (FnCtx &fc, FnInfo *f, std::vector<Expr *> &args, location_t loc,
	    vec<tree, va_gc> *&av)
{
  resolve_fn (f);
  size_t np = f->params.size ();
  size_t na = args.size ();
  size_t fixed = f->variadic ? np - 1 : np;
  bool ok = true;
  /* As V's documentation has it, the fields of the struct of the last
     parameter may be given by name after leaving out options before it,
     `configure(value: 1)` of `fn configure(opt ?int, config Config)`:
     those are none.  */
  VType *last_pt = np ? unalias (f->params[np - 1]) : nullptr;
  if (last_pt && last_pt->kind == TK_PTR)
    last_pt = unalias (last_pt->elem);
  if (!f->variadic && na >= 1 && na < np
      && args[na - 1]->kind == E_STRUCT_INIT && !args[na - 1]->type
      && last_pt->kind == TK_STRUCT
      && unalias (f->params[na - 1])->kind == TK_OPTION)
    {
      bool all_options = true;
      for (size_t k = na - 1; k + 1 < np; k++)
	if (unalias (f->params[k])->kind != TK_OPTION)
	  all_options = false;
      if (all_options)
	{
	  std::vector<Expr *> ex (args.begin (), args.end () - 1);
	  for (size_t k = na - 1; k + 1 < np; k++)
	    ex.push_back (new_expr (E_NONE, args[na - 1]->loc));
	  ex.push_back (args[na - 1]);
	  return lower_args (fc, f, ex, loc, av);
	}
    }
  /* As with the official compiler, an array decomposed with `...` as the
     last argument of a function that is not variadic supplies the rest of
     its parameters, from its first elements, and panics when it has too
     few.  */
  bool reflected = fc.reflected_call;
  fc.reflected_call = false;
  if (!f->variadic && na >= 1 && na <= np && args[na - 1]->kind == E_SPREAD)
    {
      Expr *sp = args[na - 1];
      Value arr = lower_expr (fc, sp->a);
      if (!arr.ok ())
	return false;
      VType *au = unalias (arr.type);
      if (au->kind != TK_ARRAY && au->kind != TK_FIXED)
	{
	  error_at (sp->loc, "%<...%> needs an array, not %qs",
		    arr.type->name.c_str ());
	  return false;
	}
      size_t need = np - (na - 1);
      /* An array literal: an error, as with the official compiler.  */
      size_t known = sp->a->kind == E_ARRAY_LIT ? sp->a->args.size ()
		     : need;
      if (known < need)
	{
	  error_at (sp->loc, "array decompose has %u %s but %u are needed "
		    "for %qs", (unsigned) known,
		    known == 1 ? "element" : "elements", (unsigned) need,
		    f->name.c_str ());
	  return false;
	}
      static unsigned counter;
      std::string name = "__v_decompose_" + std::to_string (counter++);
      tree tmp = fc.tmp_for (arr.type);
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, arr.t));
      LocalVar *lv = fc.declare (name, arr.type, tmp, false, sp->loc);
      lv->implicit = true;
      lv->used = true;
      tree len = au->kind == TK_ARRAY ? arr_field (tmp, "len")
		 : isize_cst (au->len);
      tree have = save_to_tmp (fc, fold_convert (gcc_type (bt.i64), len));
      auto cat = [] (tree a, tree b) {
	return build_call_n (rt ("__v_string_concat"), 2, a, b);
      };
      std::string needed = " but " + std::to_string (need)
			   + (need == 1 ? " element is needed"
			      : " elements are needed");
      tree msg = cat (cat (build_v_string ("array decompose: array has "),
			   build_call_n (rt ("__v_i64_str"), 1, have)),
		      build3 (COND_EXPR, gcc_string_type (),
			      build2 (EQ_EXPR, boolean_type_node, have,
				      build_int_cst (TREE_TYPE (have), 1)),
			      build_v_string (" element" + needed),
			      build_v_string (" elements" + needed)));
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (LT_EXPR, boolean_type_node, have,
			      build_int_cst (TREE_TYPE (have), need)),
		      build_panic_str (msg, sp->loc), build_empty_stmt (loc)));
      /* The variadic parameter of a generic function that its caller gives
	 values of one type, `call('name', 1, 2)': as with the official
	 compiler, it may supply functions of other parameters, of which
	 only those that fit the values are called.  */
      Expr *px = strip_parens (sp->a);
      const Param *vp = px->kind == E_IDENT && fc.fn && fc.fn->decl
			&& !fc.fn->decl->sig.params.empty ()
			? &fc.fn->decl->sig.params.back () : nullptr;
      bool pack = vp && vp->name == px->name && vp->type
		  && (vp->is_variadic || vp->type->kind == TR_VARIADIC);
      if (pack)
	{
	  TypeRef *et = vp->type->kind == TR_VARIADIC ? vp->type->elem
			: vp->type;
	  pack = et && et->kind == TR_NAME && et->mod.empty ()
		 && fc.subst.count (et->name);
	}
      std::vector<Expr *> ex (args.begin (), args.end () - 1);
      for (size_t k = 0; k < need; k++)
	{
	  VType *dt = f->params[na - 1 + k];
	  VType *du = unalias (dt);
	  bool from_string = unalias (au->elem)->kind == TK_STRING
			     && (du->kind == TK_INT || du->kind == TK_FLOAT
				 || du->kind == TK_BOOL)
			     && du->name != "rune" && du->name != "char"
			     && du->name != "uint";
	  if ((pack || reflected) && !from_string
	      && !f->param_mut[na - 1 + k] && !type_has_generic (dt)
	      && unalias (au->elem) != du
	      && !v_converts_quietly (fc, au->elem, dt, "argument"))
	    {
	      /* The official compiler passes zeros of the parameters'
		 types.  */
	      if (!flag_v_issue_compatible)
		fc.add (build_panic ("array decompose: elements of type "
				     + au->elem->name + " for a parameter of "
				     "type " + dt->name, sp->loc));
	      static unsigned zero_counter;
	      Expr *id = new_expr (E_IDENT, sp->loc);
	      id->name = "__v_zero_" + std::to_string (zero_counter++);
	      tree zt = fc.tmp_for (dt);
	      Value z = zero_val (dt);
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (zt), zt, z.t));
	      LocalVar *zv = fc.declare (id->name, dt, zt, false, sp->loc);
	      zv->implicit = true;
	      zv->used = true;
	      ex.push_back (id);
	      continue;
	    }
	  Expr *id = new_expr (E_IDENT, sp->loc);
	  id->name = name;
	  Expr *in = new_expr (E_INT, sp->loc);
	  in->name = std::to_string (k);
	  Expr *ix = new_expr (E_INDEX, sp->loc);
	  ix->a = id;
	  ix->b = in;
	  /* As with the official compiler, the strings of `...args` in a
	     reflected method call are converted to the numbers and bools
	     that the parameters are, as `s.int()` converts them.  */
	  if ((reflected || pack) && from_string)
	    {
	      Expr *sel = new_expr (E_SELECTOR, sp->loc);
	      sel->a = ix;
	      sel->name = du->name;
	      Expr *call = new_expr (E_CALL, sp->loc);
	      call->a = sel;
	      ix = call;
	    }
	  ex.push_back (ix);
	}
      return lower_args (fc, f, ex, loc, av);
    }
  /* As with the official compiler, an array decomposed into a variadic
     function whose last fixed parameter has no argument supplies it from
     its first element, and its other elements to the variadic part.  */
  if (f->variadic && na >= 1 && na == fixed
      && args[na - 1]->kind == E_SPREAD)
    {
      Expr *sp = args[na - 1];
      Value arr = lower_expr (fc, sp->a);
      if (!arr.ok ())
	return false;
      if (unalias (arr.type)->kind != TK_ARRAY)
	{
	  error_at (sp->loc, "%<...%> needs an array, not %qs",
		    arr.type->name.c_str ());
	  return false;
	}
      static unsigned counter;
      std::string name = "__v_spread_" + std::to_string (counter++);
      tree tmp = fc.tmp_for (arr.type);
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, arr.t));
      LocalVar *lv = fc.declare (name, arr.type, tmp, false, sp->loc);
      lv->implicit = true;
      lv->used = true;
      std::vector<Expr *> ex (args.begin (), args.end () - 1);
      Expr *id = new_expr (E_IDENT, sp->loc);
      id->name = name;
      Expr *zero = new_expr (E_INT, sp->loc);
      zero->name = "0";
      Expr *first = new_expr (E_INDEX, sp->loc);
      first->a = id;
      first->b = zero;
      ex.push_back (first);
      Expr *one = new_expr (E_INT, sp->loc);
      one->name = "1";
      Expr *range = new_expr (E_RANGE, sp->loc);
      range->a = one;
      Expr *rest = new_expr (E_INDEX, sp->loc);
      rest->a = id;
      rest->b = range;
      /* Where the elements are arrays of what the variadic parameter
	 collects, `concat[int](...[][]int)' of `fn concat[T](a []T, b ...T)',
	 the second one is what it collects.  */
      VType *vt = unalias (f->params[np - 1]), *ae = unalias (arr.type)->elem;
      if (vt->kind == TK_ARRAY && !f->is_c
	  && strip_parens (sp->a)->kind != E_ARRAY_LIT
	  && deep_unalias (ae) == deep_unalias (vt)
	  && deep_unalias (vt->elem) != deep_unalias (ae))
	{
	  tree len = arr_field (tmp, "len");
	  tree msg = build_v_string ("array decompose: too many elements for "
				     + f->name);
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (GT_EXPR, boolean_type_node, len,
				  isize_cst (2)),
			  build_panic_str (msg, sp->loc),
			  build_empty_stmt (loc)));
	  std::string vname = "__v_collected_" + std::to_string (counter);
	  tree vtmp = fc.tmp_for (vt);
	  Value none = zero_val (vt);
	  Value second = index_array (fc, Value (tmp, arr.type),
				      Value (isize_cst (1), bt.int_),
				      sp->loc, false);
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (GT_EXPR, boolean_type_node, len,
				  isize_cst (1)),
			  build2 (MODIFY_EXPR, TREE_TYPE (vtmp), vtmp,
				  second.t),
			  build2 (MODIFY_EXPR, TREE_TYPE (vtmp), vtmp,
				  none.t)));
	  LocalVar *cv = fc.declare (vname, vt, vtmp, false, sp->loc);
	  cv->implicit = true;
	  cv->used = true;
	  rest = new_expr (E_IDENT, sp->loc);
	  rest->name = vname;
	}
      Expr *spread = new_expr (E_SPREAD, sp->loc);
      spread->a = rest;
      ex.push_back (spread);
      return lower_args (fc, f, ex, loc, av);
    }
  /* A call returning multiple values may supply consecutive arguments.  */
  if (na == 1 && np > 1 && !f->variadic && args[0]->kind == E_CALL)
    {
      Value v = lower_expr (fc, args[0]);
      if (v.ok () && unalias (v.type)->kind == TK_TUPLE
	  && unalias (v.type)->elems.size () == np)
	{
	  tree tmp = save_to_tmp (fc, v.t);
	  tree fld = TYPE_FIELDS (TREE_TYPE (tmp));
	  for (size_t i = 0; i < np; i++, fld = DECL_CHAIN (fld))
	    {
	      Value e (build3 (COMPONENT_REF, TREE_TYPE (fld), tmp, fld,
			       NULL_TREE), unalias (v.type)->elems[i]);
	      Value c = convert_to (fc, e, f->params[i], loc, "argument");
	      if (!c.ok ())
		return false;
	      vec_safe_push (av, c.t);
	    }
	  return true;
	}
    }
  /* Calls returning multiple values among other arguments:
     `digits(pair(), 4)`.  */
  if (!f->variadic && na > 1 && na < np)
    {
      std::vector<size_t> widths (na, 1);
      size_t total = 0;
      bool any = false;
      for (size_t i = 0; i < na; i++)
	{
	  if (args[i]->kind == E_CALL)
	    {
	      bool saved = fc.discard;
	      fc.discard = true;
	      fc.push_stmts ();
	      Value v = lower_expr (fc, args[i]);
	      fc.pop_stmts ();
	      fc.discard = saved;
	      if (v.ok () && unalias (v.type)->kind == TK_TUPLE)
		{
		  widths[i] = unalias (v.type)->elems.size ();
		  any = true;
		}
	    }
	  total += widths[i];
	}
      if (any && total == np)
	{
	  /* Each call giving several values is evaluated once, in order,
	     into variables, whose values are then the arguments that it
	     supplies, lowered as the others are, `mut` ones included.  */
	  std::vector<Expr *> ex;
	  for (size_t i = 0; i < na; i++)
	    {
	      if (widths[i] == 1)
		{
		  ex.push_back (args[i]);
		  continue;
		}
	      Value v = lower_expr (fc, args[i]);
	      if (!v.ok ())
		return false;
	      tree tmp = save_to_tmp (fc, v.t);
	      tree fld = TYPE_FIELDS (TREE_TYPE (tmp));
	      for (size_t k = 0; k < widths[i]; k++, fld = DECL_CHAIN (fld))
		{
		  static unsigned counter;
		  std::string name = "__v_multi_" + std::to_string (counter++);
		  VType *et = unalias (v.type)->elems[k];
		  tree el = fc.tmp (TREE_TYPE (fld));
		  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (el), el,
				  build3 (COMPONENT_REF, TREE_TYPE (fld), tmp,
					  fld, NULL_TREE)));
		  LocalVar *lv = fc.declare (name, et, el, false, args[i]->loc);
		  lv->implicit = true;
		  lv->used = true;
		  Expr *id = new_expr (E_IDENT, args[i]->loc);
		  id->name = name;
		  ex.push_back (id);
		}
	    }
	  return lower_args (fc, f, ex, loc, av);
	}
    }
  /* The arguments before those that may change what they read are
     evaluated before them.  */
  size_t captured = 0;
  for (size_t i = 0; i < fixed; i++)
    {
      if (i < na)
	capture_args (fc, av, captured, later_args_change_state (args, i));
      VType *pt = f->params[i];
      if (i >= na)
	{
	  /* Omitted trailing arguments: @[params] structs and options.  */
	  VType *upt = unalias (pt);
	  if (upt->kind == TK_STRUCT && upt->st)
	    {
	      resolve_struct (upt);
	      if (upt->st->is_params)
		{
		  Expr fake;
		  fake.kind = E_STRUCT_INIT;
		  fake.loc = loc;
		  Value v = lower_struct_init (fc, &fake, pt);
		  if (!v.ok ())
		    return false;
		  vec_safe_push (av, v.t);
		  continue;
		}
	    }
	  if (upt->kind == TK_OPTION)
	    {
	      vec_safe_push (av, option_none (pt).t);
	      continue;
	    }
	  error_at (loc, "%qs expects %u arguments, but got %u",
		    f->name.c_str (), (unsigned) fixed, (unsigned) na);
	  return false;
	}
      Expr *a = args[i];
      if (f->param_mut[i])
	{
	  /* What is passed may be replaced, if it is a sum or an option,
	     and what is in it.  The official V compiler drops no casts
	     where a reference is passed.  */
	  VType *upt = unalias (pt);
	  Expr *ax = a;
	  while (ax->kind == E_PAREN && ax->a)
	    ax = ax->a;
	  if (!flag_v_issue_compatible
	      || !(ax->kind == E_PREFIX && ax->op == T_AMP))
	    invalidate_casts (fc, a, (upt->kind == TK_SUM
				      || (upt->kind == TK_OPTION
					  && !flag_v_issue_compatible))
				     && !narrowed_from_other (fc, a, pt));
	  /* Also in unsafe code, as with the official V compiler.  */
	  if (!a->is_mut && !a->is_shared && !f->is_c)
	    error_at (a->loc, "function %qs takes a %<mut%> argument here; "
			      "write %<mut %s%>", f->name.c_str (),
		      expr_to_string (a).c_str ());
	  bool is_shared_param = f->decl && i < f->decl->sig.params.size ()
				 && f->decl->sig.params[i].is_shared;
	  if (is_shared_param)
	    {
	      /* Pass the shared block pointer.  */
	      tree blk;
	      std::string sname;
	      VType *st = nullptr;
	      if (shared_block (fc, a, &blk, &sname, &st)
		  && !promoted_field_p (fc, a))
		{
		  auto held = [] (VType *t) {
		    t = unalias (t);
		    while (t && t->elem
			   && (t->kind == TK_SHARED || t->kind == TK_PTR))
		      t = unalias (t->elem);
		    return t;
		  };
		  if (st && held (st) != held (pt) && !type_has_generic (pt))
		    {
		      error_at (a->loc, "cannot use %qs as %<shared %s%> "
				"argument", st->name.c_str (),
				pt->name.c_str ());
		      ok = false;
		      continue;
		    }
		  vec_safe_push (av, blk);
		  continue;
		}
	      error_at (a->loc, "expected a shared variable");
	      ok = false;
	      continue;
	    }
	  /* `mut &value` for a `mut p &T` parameter: the pointer is kept in
	     temporary storage for the call, so changes through it reach
	     VALUE, and rebinding it does not rebind the caller's value.  */
	  if (a->kind == E_PREFIX && a->op == T_AMP
	      && unalias (pt)->kind == TK_PTR)
	    {
	      Value pv = lower_expr (fc, a, pt);
	      if (!pv.ok ())
		{
		  ok = false;
		  continue;
		}
	      /* For a `mut value T` of a generic T, `mut &value` passes the
		 reference to VALUE, as with the official V compiler.  */
	      bool generic_param
		= f->decl && i < f->decl->sig.params.size ()
		  && f->decl->sig.params[i].type
		  && f->decl->sig.params[i].type->kind == TR_NAME
		  && f->decl->sig.params[i].type->mod.empty ()
		  && std::find (f->decl->generic_params.begin (),
				f->decl->generic_params.end (),
				f->decl->sig.params[i].type->name)
		     != f->decl->generic_params.end ();
	      /* As with the official compiler, `mut &p` of a reference P
		 passes P's own storage, which the callee may rebind.  */
	      if ((generic_param || unalias (pt)->kind == TK_PTR)
		  && unalias (pv.type)->kind == TK_PTR
		  && unalias (unalias (pv.type)->elem) == unalias (pt))
		{
		  vec_safe_push (av, pv.t);
		  continue;
		}
	      Value c = convert_to (fc, pv, pt, a->loc, "argument");
	      if (!c.ok ())
		{
		  ok = false;
		  continue;
		}
	      tree tmp = fc.tmp (TREE_TYPE (c.t));
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, c.t));
	      vec_safe_push (av, addr_of (fc, Value (tmp, pt)));
	      continue;
	    }
	  /* As with the official compiler, a `mut` argument may be an array
	     or map literal, or what a call gives: a value of its own, on the
	     heap, as the callee may keep a reference to it; but not a struct
	     literal, unless the parameter's type involves a type parameter,
	     of the function or of its receiver, or is an interface.  */
	  FnInfo *tmpl = f->generic_of ? f->generic_of : f;
	  std::function<bool (TypeRef *)> generic_ref = [&] (TypeRef *tr) {
	    if (!tr)
	      return false;
	    if (tr->kind == TR_NAME && tr->mod.empty ()
		&& std::find (tmpl->generic_params.begin (),
			      tmpl->generic_params.end (), tr->name)
		   != tmpl->generic_params.end ())
	      return true;
	    for (TypeRef *x : tr->args)
	      if (generic_ref (x))
		return true;
	    return generic_ref (tr->elem) || generic_ref (tr->elem2);
	  };
	  bool generic_mut
	    = f->decl && i < f->decl->sig.params.size ()
	      && (generic_ref (f->decl->sig.params[i].type)
		  || unalias (pt)->kind == TK_IFACE);
	  if (ax->kind == E_STRUCT_INIT && !f->is_c && !generic_mut)
	    {
	      error_at (a->loc, "cannot pass a struct initialization as "
			"%<mut%>, you may want to use a variable %<mut var := "
			"%s{....}%>",
			(pt->kind == TK_PTR ? pt->elem : pt)->name.c_str ());
	      ok = false;
	      continue;
	    }
	  if (mut_opt_param_p (pt) && !f->is_c)
	    {
	      tree d = mut_option_arg (fc, a, pt,
				       v_fn_may_keep_param (f, (int) i));
	      if (d)
		vec_safe_push (av, d);
	      else
		ok = false;
	      continue;
	    }
	  /* So is the value of an unsafe block, as with the official
	     compiler: `mut unsafe { &T(p) }`.  */
	  if (ax->kind == E_ARRAY_LIT || ax->kind == E_ARRAY_INIT
	      || ax->kind == E_MAP_LIT || ax->kind == E_STRUCT_INIT
	      || ax->kind == E_UNSAFE
	      || (ax->kind == E_CALL && !first_last_call (ax)))
	    {
	      Value tv = lower_expr (fc, ax, pt);
	      if (!tv.ok ())
		{
		  ok = false;
		  continue;
		}
	      if (unalias (tv.type)->kind == TK_PTR
		  && unalias (unalias (tv.type)->elem) == unalias (pt))
		{
		  vec_safe_push (av, tv.t);
		  continue;
		}
	      iface_mut_arg = true;
	      tv = convert_to (fc, tv, pt, a->loc, "argument");
	      iface_mut_arg = false;
	      if (!tv.ok ())
		{
		  ok = false;
		  continue;
		}
	      vec_safe_push (av, heap_box (fc, tv).t);
	      continue;
	    }
	  /* As with the official compiler, `mut obj.$(field.name)?' gives an
	     option that is none a value first, which the callee then
	     changes, in a function that has no none to return.  */
	  if (ax->kind == E_OR && ax->or_kind == OR_PROPAGATE_OPT
	      && strip_parens (ax->a)->kind == E_COMPTIME_SELECTOR
	      && !(fc.ret && unalias (fc.ret)->kind == TK_OPTION))
	    {
	      Value o = lower_lvalue (fc, ax->a);
	      VType *ou = o.ok () && o.lvalue && !o.mut_opt
			  ? unalias (o.type) : nullptr;
	      if (ou && ou->kind == TK_OPTION)
		{
		  tree none = build2 (NE_EXPR, boolean_type_node,
				      component (o.t, "state"),
				      build_zero_cst (unsigned_char_type_node));
		  fc.push_stmts ();
		  Value d = flag_v_issue_compatible ? zero_val (ou->elem)
			    : default_value (fc, ou->elem, a->loc);
		  d = d.ok () ? wrap_option (fc, d, o.type, a->loc) : d;
		  if (d.ok ())
		    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (o.t), o.t, d.t));
		  tree fill = fc.pop_stmts ();
		  fc.add (build3 (COND_EXPR, void_type_node, none, fill,
				  build_empty_stmt (a->loc)));
		}
	    }
	  /* A smart cast of what is passed is not what a parameter of its
	     declared type takes, as with the official compiler: the
	     callee may replace the whole value.  */
	  std::string cpath;
	  const SmartCast *sc = expr_path (a, cpath) ? fc.find_cast (cpath)
						     : nullptr;
	  std::string saved_uncast = fc.uncast_path;
	  if (sc && unalias (sc->from) == unalias (pt))
	    fc.uncast_path = cpath;
	  /* `mut a[1..]`: the slice refers to the elements of A.  */
	  Value v = is_slice_expr (a) ? lower_slice_view (fc, a)
				      : lower_lvalue (fc, a);
	  fc.uncast_path = saved_uncast;
	  if (!v.ok ())
	    {
	      ok = false;
	      continue;
	    }
	  if (unalias (v.type)->kind == TK_PTR
	      && unalias (unalias (v.type)->elem) == unalias (pt))
	    {
	      if (!f->is_c)
		check_mut_arg (fc, a, v);
	      vec_safe_push (av, v.t);
	      continue;
	    }
	  if (!v.lvalue)
	    {
	      error_at (a->loc, "%<mut%> arguments must be variables");
	      ok = false;
	      continue;
	    }
	  if (!f->is_c)
	    {
	      check_mut_arg (fc, a, v);
	      v = lend_place (fc, v, v_fn_may_keep_param (f, (int) i)
				     || unalias (pt)->kind == TK_IFACE, true,
			      a->loc);
	      if (!v.ok ())
		{
		  ok = false;
		  continue;
		}
	    }
	  if (unalias (v.type) != unalias (pt) && !type_has_generic (pt))
	    {
	      if (unalias (pt)->kind == TK_IFACE)
		{
		  /* The interface value refers to the argument, which the
		     function changes, and lives on the heap, as with the
		     official V compiler, as the function may keep the
		     reference to it.  */
		  VType *vu = unalias (v.type);
		  if (vu->kind != TK_IFACE && vu->kind != TK_PTR
		      && vu->kind != TK_VOIDPTR)
		    v = Value (addr_of (fc, v), ptr_to (v.type));
		  iface_mut_arg = true;
		  Value c = convert_to (fc, v, pt, a->loc, "argument");
		  iface_mut_arg = false;
		  if (!c.ok ())
		    {
		      ok = false;
		      continue;
		    }
		  vec_safe_push (av, heap_box (fc, c).t);
		  continue;
		}
	      /* As V's documentation has it, a fixed array passed to a mut
		 array of its elements is borrowed: the array refers to its
		 elements, until it grows.  */
	      VType *vu = unalias (v.type), *pu = unalias (pt);
	      if (vu->kind == TK_FIXED && pu->kind == TK_ARRAY && vu->elem
		  && pu->elem && unalias (vu->elem) == unalias (pu->elem))
		{
		  tree at_g = gcc_array_type ();
		  vec<constructor_elt, va_gc> *ce = NULL;
		  CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "data"),
					  fold_convert (ptr_type_node,
							addr_of (fc, v)));
		  CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "len"),
					  isize_cst (vu->len));
		  CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "cap"),
					  isize_cst (vu->len));
		  CONSTRUCTOR_APPEND_ELT (ce, find_field (at_g, "element_size"),
					  elem_size_tree (vu->elem));
		  /* On the heap if the callee may keep a reference to it,
		     as V's documentation has it.  */
		  Value hv (build_constructor (at_g, ce), pt);
		  if (v_fn_may_keep_param (f, (int) i))
		    {
		      vec_safe_push (av, heap_box (fc, hv).t);
		      continue;
		    }
		  tree hdr = fc.tmp (at_g);
		  v_mark_addressable (hdr);
		  fc.add (build2 (MODIFY_EXPR, at_g, hdr, hv.t));
		  vec_safe_push (av, build_fold_addr_expr (hdr));
		  continue;
		}
	      /* As V's documentation has it, a voidptr is passed as the
		 reference that the parameter is, which needs unsafe as other
		 conversions of one do.  */
	      if (vu->kind == TK_VOIDPTR && pu->kind != TK_PTR && !f->is_c)
		{
		  if (fc.unsafe_depth == 0 && !translated_code (fc)
		      && unsafe_rule (fc, a->loc, Upstream::none, "cannot use "
				      "%qs as %<mut %s%> argument outside "
				      "%<unsafe%>", v.type->name.c_str (),
				      pt->name.c_str ()))
		    {
		      ok = false;
		      continue;
		    }
		  vec_safe_push (av, fold_convert (build_pointer_type
						     (gcc_type (pt)), v.t));
		  continue;
		}
	      /* As with the official compiler, a reflected call passes the
		 struct that its argument embeds where the method takes it.  */
	      if (reflected && vu->kind == TK_STRUCT && pu->kind == TK_STRUCT)
		{
		  std::function<Value (Value)> embedded
		    = [&] (Value s) -> Value {
		    VType *su = unalias (s.type);
		    resolve_struct (su);
		    for (auto &fi : su->st->fields)
		      if (fi.is_embed && unalias (fi.type) == pu)
			return field_access (fc, s, fi.name, a->loc, true);
		    for (auto &fi : su->st->fields)
		      if (fi.is_embed && unalias (fi.type)->kind == TK_STRUCT)
			{
			  Value r = embedded (field_access (fc, s, fi.name,
							    a->loc, true));
			  if (r.ok ())
			    return r;
			}
		    return error_value ();
		  };
		  Value ev = embedded (v);
		  if (ev.ok () && !union_read_ok (fc, ev, a->loc))
		    {
		      ok = false;
		      continue;
		    }
		  if (ev.ok ())
		    {
		      vec_safe_push (av, addr_of (fc, ev));
		      continue;
		    }
		}
	      /* The official compiler passes a value to a `mut p &T` of a
		 function value as `mut &value`.  */
	      if (flag_v_issue_compatible && !f->decl && !f->is_c
		  && pu->kind == TK_PTR && pu->elem
		  && unalias (pu->elem) == vu)
		{
		  tree tmp = fc.tmp (gcc_type (pt));
		  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp,
				  fold_convert (TREE_TYPE (tmp),
						addr_of (fc, v))));
		  vec_safe_push (av, addr_of (fc, Value (tmp, pt)));
		  continue;
		}
	      error_at (a->loc, "cannot use %qs as %<mut %s%> argument",
			v.type->name.c_str (), pt->name.c_str ());
	      ok = false;
	      continue;
	    }
	  vec_safe_push (av, addr_of (fc, v));
	  continue;
	}
      /* As with the official compiler, which does not look into generic
	 functions, an argument is `mut` only where the parameter is.  */
      if (a->is_mut && !translated_code (fc)
	  && stricter_rule (a->loc, fc.subst.empty () ? Upstream::error
						     : Upstream::none,
			    "parameter %<%s%> of %qs is not %<mut%>, so "
			    "%<mut%> is not needed",
			    i < f->param_names.size ()
			    && !f->param_names[i].empty ()
			    ? f->param_names[i].c_str ()
			    : std::to_string (i + 1).c_str (),
			    f->name.c_str ()))
	{
	  ok = false;
	  continue;
	}
      /* A shared value that nothing has locked, which the official V
	 compiler lets be used otherwise with -fv-issue-compatible, is not
	 passed to a V function, but as the shared block that a shared
	 parameter takes.  */
      if (!f->is_c && unalias (pt)->kind != TK_SHARED
	  && refuse_unlocked_read (fc, a, "passed as non-mut argument"))
	{
	  ok = false;
	  continue;
	}
      /* C functions keep C's rules for null pointers.  */
      if (f->is_c)
	{
	  Expr *x = a;
	  while (x->kind == E_PAREN && x->a)
	    x = x->a;
	  fc.null_ok.push_back (x);
	}
      /* The value of an unsafe block, an if or a match passed to a
	 reference gets its type from its branches, so that a value is passed
	 by reference as it would be by itself.  */
      VType *want = pt;
      Expr *sa = strip_parens (a);
      if (unalias (pt)->kind == TK_PTR && unalias (pt)->elem
	  && (sa->kind == E_UNSAFE || sa->kind == E_IF || sa->kind == E_MATCH))
	{
	  VType *el = unalias (unalias (pt)->elem);
	  VType *given = el->kind == TK_STRUCT ? el
			 : f->is_c ? nullptr : expr_type_quiet (fc, sa);
	  if (given && unalias (given) == el)
	    want = nullptr;
	}
      /* A range of a fixed array passed to a reference to an array
	 borrows its elements, as V's documentation has it.  */
      bool view = false;
      if (is_slice_expr (sa))
	{
	  VType *pu = unalias (pt);
	  if (pu->kind == TK_OPTION && pu->elem)
	    pu = unalias (pu->elem);
	  if (pu->kind == TK_PTR && pu->elem
	      && unalias (pu->elem)->kind == TK_ARRAY)
	    if (VType *st = expr_type_quiet (fc, sa->a))
	      {
		st = unalias (st);
		if (st->kind == TK_PTR && st->elem)
		  st = unalias (st->elem);
		view = st->kind == TK_FIXED;
	      }
	}
      bool saved_view = fc.slice_view;
      if (view)
	fc.slice_view = true;
      /* A smart cast of what is passed to a parameter of its declared
	 type, or of a reference to it, is not taken: the parameter gets the
	 whole value, as with the official compiler, whatever it holds
	 now.  */
      std::string apath;
      const SmartCast *asc = expr_path (sa, apath) ? fc.find_cast (apath)
			     : nullptr;
      std::string saved_uncast_arg = fc.uncast_path;
      VType *wt = unalias (pt)->kind == TK_PTR && unalias (pt)->elem
		  ? unalias (unalias (pt)->elem) : unalias (pt);
      if (asc && asc->from && unalias (asc->from) == wt
	  && (wt->kind == TK_SUM || wt->kind == TK_IFACE))
	fc.uncast_path = apath;
      fc.fn_lit_arg = sa->kind == E_FN_LIT;
      Expr *saved_fva = fc.fn_value_arg;
      fc.fn_value_arg = sa;
      Value v = lower_expr (fc, a, want);
      fc.fn_value_arg = saved_fva;
      fc.fn_lit_arg = false;
      fc.uncast_path = saved_uncast_arg;
      fc.slice_view = saved_view;
      if (f->is_c)
	fc.null_ok.pop_back ();
      if (!v.ok ())
	{
	  ok = false;
	  continue;
	}
      /* As with the official compiler, a V function's voidptr takes a
	 variable, or a part of one, reflected fields included, that is no
	 reference by its address, as it does an array literal, and, in a
	 generic function, a struct literal; for a struct, that is
	 deprecated.  The push method of a Channel takes a literal too.  */
      if (!f->is_c && unalias (pt)->kind == TK_VOIDPTR)
	{
	  Expr *x = strip_parens (a);
	  bool push_lit = f->name == "push" && f->recv
			  && unalias (f->recv)->name.size () >= 7
			  && unalias (f->recv)->name.compare
			       (unalias (f->recv)->name.size () - 7, 7,
				"Channel") == 0
			  && (x->kind == E_INT || x->kind == E_FLOAT
			      || x->kind == E_BOOL || x->kind == E_CHAR
			      || x->kind == E_STRING || x->kind == E_INTERP);
	  /* A constant of a literal is a value like any other there.  */
	  bool const_lit = (x->kind == E_IDENT || x->kind == E_SELECTOR)
			   && (v.type->kind == TK_INT_LIT
			       || v.type->kind == TK_FLOAT_LIT);
	  if (push_lit || const_lit)
	    v = default_literal (v);
	  VType *vu = unalias (v.type);
	  bool val = vu->kind != TK_PTR && vu->kind != TK_VOIDPTR
		     && vu->kind != TK_NIL && vu->kind != TK_FN
		     && vu->kind != TK_CHAN && vu->kind != TK_THREAD
		     && vu->kind != TK_INT_LIT && vu->kind != TK_FLOAT_LIT
		     && !is_error (v.type);
	  bool place = v.lvalue && (x->kind == E_IDENT
				    || x->kind == E_SELECTOR
				    || x->kind == E_INDEX
				    || x->kind == E_COMPTIME_SELECTOR);
	  bool temp = (x->kind == E_ARRAY_LIT && vu->kind == TK_ARRAY)
		      || (x->kind == E_STRUCT_INIT && !fc.subst.empty ())
		      || push_lit || const_lit;
	  if (val && (place || temp))
	    {
	      /* Not of a mut parameter, which is a reference already.  */
	      if (vu->kind == TK_STRUCT && !fc.discard && !v.mut_ref)
		warning_at (a->loc, 0, "automatic %qs referencing into "
			    "%<voidptr%> is deprecated; use %<foo(&x)%> "
			    "instead of %<foo(x)%>", v.type->name.c_str ());
	      tree pa = place ? addr_of (fc, v) : heap_box (fc, v).t;
	      vec_safe_push (av, fold_convert (gcc_type (pt), pa));
	      continue;
	    }
	}
      /* The official compiler passes a raw string literal as a C string.  */
      if (strip_parens (a)->kind == E_STRING
	  && strip_parens (a)->str_kind == 'r'
	  && unalias (v.type)->kind == TK_STRING
	  && unalias (pt)->kind == TK_PTR && unalias (pt)->elem
	  && unalias (unalias (pt)->elem)->kind == TK_INT
	  && unalias (unalias (pt)->elem)->bits == 8)
	v = Value (fold_convert (gcc_type (pt),
				 component (save_to_tmp (fc, v.t), "str")),
		   pt);
      /* A bool is an integer to C.  */
      if (f->is_c && unalias (v.type)->kind == TK_BOOL && is_integer (pt))
	v = Value (fold_convert (gcc_type (pt), v.t), pt);
      if (f->is_c && !fc.discard && unalias (pt)->kind == TK_FN)
	{
	  if (!v.src)
	    v.src = a;
	  v = c_callback (v, pt);
	}
      /* As with the official compiler, a function is no argument for an
	 interface, but for a variadic one.  */
      if (unalias (pt)->kind == TK_IFACE && unalias (v.type)->kind == TK_FN
	  && !f->is_c && fc.subst.empty ())
	{
	  error_at (a->loc, "cannot implement interface %qs using a function",
		    pt->name.c_str ());
	  ok = false;
	  continue;
	}
      bool saved_kept = fc.arg_kept;
      fc.arg_kept = v_fn_may_keep_param (f, (int) i);
      VType *ref = unalias (pt);
      if (ref->kind == TK_OPTION && ref->elem)
	ref = unalias (ref->elem);
      if (!f->is_c && ref->kind == TK_PTR && !is_ptr_like (unalias (v.type)))
	v = lend_place (fc, v, fc.arg_kept, false, a->loc);
      Value c = convert_to (fc, v, pt, a->loc,
			    f->is_c ? "C argument" : "argument");
      fc.arg_kept = saved_kept;
      if (!c.ok ())
	{
	  ok = false;
	  continue;
	}
      vec_safe_push (av, c.t);
    }
  if (f->variadic && fixed < na)
    capture_args (fc, av, captured, later_args_change_state (args, fixed));
  if (f->variadic)
    {
      VType *at = f->params[np - 1];
      VType *et = unalias (at)->elem;
      /* As with the official compiler, the variadic parameter of the
	 function that calls passed alone stands for the variadic
	 arguments, where it is of their type.  */
      Expr *lx = na == np ? strip_parens (args[np - 1]) : nullptr;
      bool fwd = lx && lx->kind == E_IDENT && fc.fn && fc.fn->variadic
		 && !fc.fn->param_names.empty ()
		 && fc.fn->param_names.back () == lx->name
		 && unalias (et)->kind != TK_ARRAY;
      VType *last_t = fwd ? expr_type_quiet (fc, lx) : nullptr;
      bool whole = last_t && unalias (last_t)->kind == TK_ARRAY
		   && unalias (unalias (last_t)->elem) == unalias (et);
      if (na == np && (args[np - 1]->kind == E_SPREAD || whole))
	{
	  Expr *ax = args[np - 1]->kind == E_SPREAD ? args[np - 1]->a
		     : args[np - 1];
	  Value v = lower_expr (fc, ax, at);
	  Value c = convert_to (fc, v, at, args[np - 1]->loc, "argument");
	  if (!c.ok ())
	    return false;
	  vec_safe_push (av, c.t);
	}
      else
	{
	  std::vector<tree> elems;
	  /* As in the official compiler, a V function's ...voidptr takes
	     what is no pointer by its address: that of a copy, where the
	     integers narrower than int are widened to it and f32 to f64,
	     as C's default argument promotions have it.  */
	  bool by_addr = unalias (et)->kind == TK_VOIDPTR && !f->is_c;
	  for (size_t i = fixed; i < na; i++)
	    {
	      Expr *saved_fva = fc.fn_value_arg;
	      fc.fn_value_arg = strip_parens (args[i]);
	      Value v = lower_expr (fc, args[i], et);
	      fc.fn_value_arg = saved_fva;
	      VType *vu = v.ok () ? unalias (v.type) : nullptr;
	      if (by_addr && vu && vu->kind != TK_PTR && vu->kind != TK_VOIDPTR
		  && vu->kind != TK_NIL && !is_error (v.type))
		{
		  v = default_literal (v);
		  vu = unalias (v.type);
		  VType *st = v.type;
		  if (vu->kind == TK_FLOAT && vu->bits == 32)
		    st = bt.f64;
		  else if ((vu->kind == TK_INT || vu->kind == TK_ENUM)
			   && TYPE_PRECISION (gcc_type (vu))
			      < TYPE_PRECISION (gcc_type (bt.int_)))
		    st = bt.int_;
		  tree tmp = fc.tmp_for (st);
		  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp,
				  fold_convert (TREE_TYPE (tmp), v.t)));
		  v_mark_addressable (tmp);
		  elems.push_back (fold_convert (ptr_type_node,
						 build_fold_addr_expr (tmp)));
		  continue;
		}
	      bool saved_kept = fc.arg_kept;
	      fc.arg_kept = v_fn_may_keep_param (f, (int) i);
	      Value c = convert_to (fc, v, et, args[i]->loc, "argument");
	      fc.arg_kept = saved_kept;
	      if (!c.ok ())
		{
		  ok = false;
		  continue;
		}
	      elems.push_back (c.t);
	    }
	  Value arr = make_array_from (fc, at, elems);
	  vec_safe_push (av, arr.t);
	}
    }
  else if (na > np && !f->c_variadic)
    {
      error_at (loc, "%qs expects %u arguments, but got %u", f->name.c_str (),
		(unsigned) np, (unsigned) na);
      return false;
    }
  if (f->c_variadic)
    for (size_t i = np; i < na; i++)
      {
	capture_args (fc, av, captured, later_args_change_state (args, i));
	Value v = lower_expr (fc, args[i]);
	if (!v.ok ())
	  {
	    ok = false;
	    continue;
	  }
	v = default_literal (v);
	VType *u = unalias (v.type);
	tree t = v.t;
	/* Default argument promotions.  */
	if (u->kind == TK_FLOAT && u->bits == 32)
	  t = fold_convert (double_type_node, t);
	else if (u->kind == TK_INT && u->bits < 32)
	  t = fold_convert (integer_type_node, t);
	else if (u->kind == TK_BOOL)
	  t = fold_convert (integer_type_node, t);
	vec_safe_push (av, t);
      }
  return ok;
}

/* Prepare the receiver argument of method F for the value RECV.  */

static tree
receiver_arg (FnCtx &fc, FnInfo *f, Value recv, location_t loc,
	      const std::vector<std::string> &embed_path)
{
  Value r = recv;
  for (auto &p : embed_path)
    {
      r = field_access (fc, r, p, loc);
      if (!r.ok () || !union_read_ok (fc, r, loc))
	return error_mark_node;
    }
  if (!r.ok ())
    return error_mark_node;
  VType *rt_ = f->recv;
  /* Strip pointers on the receiver value unless the method wants one.  */
  if (f->recv_shared)
    {
      error_at (loc, "calling methods with %<shared%> receivers is only "
		     "possible on shared variables");
      return error_mark_node;
    }
  VType *ut = unalias (r.type);
  /* Whether a value of type T is a receiver of F.  */
  auto fits = [&] (VType *t) {
    if (alike_under_aliases (t, rt_) || type_has_generic (rt_))
      return true;
    VType *u = unalias (t), *ur = unalias (rt_);
    /* The methods of every array.  */
    return u->kind == TK_ARRAY
	   && (ur == unalias (bt.array_struct)
	       || (ur->kind == TK_ARRAY && ur->elem
		   && unalias (ur->elem)->kind == TK_VOID));
  };
  auto refuse = [&] () -> tree {
    error_at (loc, "cannot use %qs as the receiver of %qs, a method of %qs",
	      r.type->name.c_str (), f->name.c_str (), rt_->name.c_str ());
    return error_mark_node;
  };
  if (f->recv_ptr)
    {
      if (ut->kind == TK_PTR && (unalias (ut->elem) == unalias (rt_)
				 || ut->elem == rt_))
	return fold_convert (build_pointer_type (gcc_type (rt_)), r.t);
      while (unalias (r.type)->kind == TK_PTR)
	r = deref (r);
      if (!fits (r.type))
	return refuse ();
      /* As the official V compiler has it, a mut method needs a mutable
	 receiver, which it does not require of an immutable field of a
	 mutable struct, nor of one that a reflection loop calls, nor of what
	 a rlock block locks.  */
      std::string locked;
      if (f->recv_mut && !r.is_mut && r.lvalue && r.src)
	locked = read_locked_part (fc, r.src);
      if (!locked.empty ())
	{
	  if (stricter_rule (loc, Upstream::none, "%qs has an %<rlock%> but "
			     "needs a %<lock%>", locked.c_str ()))
	    return error_mark_node;
	}
      else if (f->recv_mut && !r.is_mut && r.lvalue && fc.unsafe_depth == 0
	  && !fc.discard
	  && unsafe_rule (fc, loc, r.imm_field || r.reflected
				   || unchecked_cast_p (fc, r.src, r, true)
			  ? Upstream::none
			  : Upstream::error, "the receiver of %qs is "
			  "immutable, but the method needs a mutable one",
			  f->name.c_str ()))
	return error_mark_node;
      r = lend_place (fc, r, v_fn_may_keep_param (f, -1), f->recv_mut, loc);
      if (!r.ok ())
	return error_mark_node;
      tree a = addr_of (fc, r);
      return fold_convert (build_pointer_type (gcc_type (rt_)), a);
    }
  while (unalias (r.type)->kind == TK_PTR && unalias (rt_)->kind != TK_PTR)
    r = deref (r);
  if (!fits (r.type))
    return refuse ();
  tree t = r.t;
  if (TREE_TYPE (t) != gcc_type (rt_))
    {
      if (unalias (rt_)->kind == TK_ARRAY || AGGREGATE_TYPE_P (TREE_TYPE (t)))
	t = fold_build1 (VIEW_CONVERT_EXPR, gcc_type (rt_), t);
      else
	t = fold_convert (gcc_type (rt_), t);
    }
  return t;
}

/* The C.atomic_* functions of V's atomic.h, as GCC __atomic builtins:
   atomic_OP_SUFFIX with SUFFIX one of byte, u8, u16, u32, u64 and ptr.
   Every operation is sequentially consistent.  */

static bool
c_atomic_call (FnInfo *f, vec<tree, va_gc> *av, location_t loc, Value &out)
{
  const std::string &name = f->symbol;
  /* A hint to the processor that the program spins, which does nothing, but
     for keeping the compiler from moving the accesses of memory.  */
  if (name == "cpu_relax" && vec_safe_length (av) == 0)
    {
      tree clobbers = tree_cons (NULL_TREE, build_string (6, "memory"),
				 NULL_TREE);
      tree a = build5 (ASM_EXPR, void_type_node, build_string (0, ""),
		       NULL_TREE, NULL_TREE, clobbers, NULL_TREE);
      ASM_VOLATILE_P (a) = 1;
      out = Value (a, bt.void_);
      return true;
    }
  if (name.compare (0, 7, "atomic_") != 0)
    return false;
  tree seq_cst = build_int_cst (integer_type_node, MEMMODEL_SEQ_CST);
  unsigned nargs = vec_safe_length (av);
  if (name == "atomic_thread_fence" || name == "atomic_signal_fence")
    {
      tree fn = builtin_decl_explicit (name == "atomic_thread_fence"
				       ? BUILT_IN_ATOMIC_THREAD_FENCE
				       : BUILT_IN_ATOMIC_SIGNAL_FENCE);
      tree mo = nargs > 0 ? fold_convert (integer_type_node, (*av)[0])
			  : seq_cst;
      out = Value (build_call_expr_loc (loc, fn, 1, mo), bt.void_);
      return true;
    }
  size_t us = name.rfind ('_');
  std::string op = name.substr (7, us - 7), suffix = name.substr (us + 1);
  int bytes;
  if (suffix == "byte" || suffix == "u8")
    bytes = 1;
  else if (suffix == "u16")
    bytes = 2;
  else if (suffix == "u32")
    bytes = 4;
  else if (suffix == "u64")
    bytes = 8;
  else if (suffix == "ptr")
    bytes = POINTER_SIZE_UNITS;
  else
    return false;
  int idx = exact_log2 (bytes);
  tree itype = build_nonstandard_integer_type (bytes * BITS_PER_UNIT, 1);
  auto arg = [&] (unsigned i) -> tree
    {
      return i < nargs ? (*av)[i] : integer_zero_node;
    };
  auto val = [&] (unsigned i) -> tree
    {
      return fold_convert (itype, arg (i));
    };
  tree addr = fold_convert (ptr_type_node, arg (0));
  auto code = [&] (built_in_function base) -> tree
    {
      return builtin_decl_explicit ((built_in_function) (base + idx));
    };
  tree call;
  if (op == "load")
    call = build_call_expr_loc (loc, code (BUILT_IN_ATOMIC_LOAD_1), 2, addr,
				seq_cst);
  else if (op == "store")
    call = build_call_expr_loc (loc, code (BUILT_IN_ATOMIC_STORE_1), 3, addr,
				val (1), seq_cst);
  else if (op == "exchange")
    call = build_call_expr_loc (loc, code (BUILT_IN_ATOMIC_EXCHANGE_1), 3,
				addr, val (1), seq_cst);
  else if (op == "compare_exchange_weak" || op == "compare_exchange_strong")
    call = build_call_expr_loc (loc, code (BUILT_IN_ATOMIC_COMPARE_EXCHANGE_1),
				6, addr, fold_convert (ptr_type_node, arg (1)),
				val (2),
				op == "compare_exchange_weak"
				? boolean_true_node : boolean_false_node,
				seq_cst, seq_cst);
  else if (op == "fetch_add")
    call = build_call_expr_loc (loc, code (BUILT_IN_ATOMIC_FETCH_ADD_1), 3,
				addr, val (1), seq_cst);
  else if (op == "fetch_sub")
    call = build_call_expr_loc (loc, code (BUILT_IN_ATOMIC_FETCH_SUB_1), 3,
				addr, val (1), seq_cst);
  else if (op == "fetch_and")
    call = build_call_expr_loc (loc, code (BUILT_IN_ATOMIC_FETCH_AND_1), 3,
				addr, val (1), seq_cst);
  else if (op == "fetch_or")
    call = build_call_expr_loc (loc, code (BUILT_IN_ATOMIC_FETCH_OR_1), 3,
				addr, val (1), seq_cst);
  else if (op == "fetch_xor")
    call = build_call_expr_loc (loc, code (BUILT_IN_ATOMIC_FETCH_XOR_1), 3,
				addr, val (1), seq_cst);
  else
    return false;
  VType *rt = f->ret ? f->ret : bt.void_;
  if (unalias (rt)->kind == TK_VOID)
    out = Value (call, bt.void_);
  else
    out = Value (fold_convert (gcc_type (rt), call), rt);
  return true;
}

static Value
finish_call (FnInfo *f, tree fndecl, vec<tree, va_gc> *av, location_t loc)
{
  if (f->is_c)
    {
      Value r;
      if (c_atomic_call (f, av, loc, r))
	return r;
    }
  tree call = build_call_vec_v (fndecl, av);
  SET_EXPR_LOCATION (call, loc);
  /* A C function that maps to a GCC builtin returns the builtin's type,
     such as C int where the V declaration says int, as does a C function
     that the declaration says returns int (see fn_gcc_type).  */
  if (f->is_c && f->ret && unalias (f->ret)->kind != TK_VOID
      && TREE_TYPE (call) != gcc_type (f->ret)
      && TREE_CODE (TREE_TYPE (call)) != VOID_TYPE)
    {
      tree want = gcc_type (f->ret);
      if (INTEGRAL_TYPE_P (want) && SCALAR_FLOAT_TYPE_P (TREE_TYPE (call)))
	call = fold_build1 (FIX_TRUNC_EXPR, want, call);
      else if (!AGGREGATE_TYPE_P (want))
	call = fold_convert (want, call);
    }
  Value r (call, f->ret);
  r.noreturn = f->noreturn;
  return r;
}

/* As V's documentation has it, a function or a method that @[unsafe] marks
   is called only in unsafe code, which the official V compiler only warns
   about.  */

/* Whether the code being lowered may call @[unsafe] functions.  */

bool
unsafe_calls_ok (FnCtx &fc)
{
  return fc.unsafe_depth > 0 || fc.unsafe_fn || fc.discard
	 || translated_code (fc);
}

/* Whether the code being lowered may use what the module OF keeps private:
   the code of OF, and the generic functions of the modules that OF uses, which
   work on the types that it gives them.  */

bool
may_use_private (FnCtx &fc, Module *of)
{
  return !of || !fc.mod || of == fc.mod
	 || (!fc.subst.empty () && module_uses_p (of, fc.mod));
}

/* Report the use of F at LOC if its module keeps it private, where the
   official compiler reports PRIV.  Returns false after an error.  */

bool
check_visible_fn (FnCtx &fc, FnInfo *f, location_t loc, Upstream priv)
{
  FnDecl *d = f->decl ? f->decl
	      : f->generic_of ? f->generic_of->decl : nullptr;
  if (!d || d->is_pub || f->is_c || d->is_operator || d->is_anon
      || fc.implicit_call || may_use_private (fc, f->mod))
    return true;
  if (!fc.subst.empty ())
    priv = Upstream::none;
  if (f->recv)
    {
      VType *r = f->recv;
      return !stricter_rule (loc, priv, "method %qs is private",
			     ((r->decl ? f->mod->path + "." + r->decl->name
			       : r->name) + "." + d->name).c_str ());
    }
  return !stricter_rule (loc, priv, "function %qs is private",
			 (f->mod->path + "." + d->name).c_str ());
}

/* What the official compiler reports where F, called on RECV, is private:
   nothing for a method that an embedded struct promotes, or that a loop over
   the methods of a type gives.  */

static Upstream
private_call_upstream (FnInfo *f, const Value *recv)
{
  if (!f->recv || f->is_static_method || !recv || !recv->type)
    return Upstream::error;
  auto base = [] (VType *t) {
    t = unalias (t);
    while (t->kind == TK_PTR && t->elem)
      t = unalias (t->elem);
    return t;
  };
  VType *r = base (recv->type);
  return recv->reflected || (r->kind == TK_STRUCT && r != base (f->recv))
	 ? Upstream::none : Upstream::error;
}

void
check_unsafe_call (FnCtx &fc, FnInfo *f, location_t loc, Upstream priv)
{
  if (!check_visible_fn (fc, f, loc, priv))
    return;
  if (unsafe_calls_ok (fc))
    return;
  /* V's documentation names free, strlen and strncmp, which the official
     compiler accepts anywhere.  */
  if (f->is_c && c_memory_function_p (f->name))
    {
      stricter_rule (loc, Upstream::none, "%<C.%s%> must be called from an "
		     "%<unsafe%> block, as nothing checks the memory that it "
		     "accesses", f->name.c_str ());
      return;
    }
  FnDecl *d = f->decl ? f->decl
	      : f->generic_of ? f->generic_of->decl : nullptr;
  const Attr *ua = d ? find_attr (d->attrs, "unsafe") : nullptr;
  if (!ua)
    return;
  /* In the library, @[unsafe: gvc] marks a function that the official one
     does not mark, and @[unsafe: null] one that is unsafe where the zero
     value of what it returns is null.  */
  if (ua->has_arg && ua->arg == "null")
    {
      std::string field;
      if (const char *kind = null_in_zero (f->ret, &field, true))
	stricter_rule (loc, Upstream::none, "%qs may return a null %s here, "
		       "so that it must be called from an %<unsafe%> block",
		       d->name.c_str (), kind);
      return;
    }
  if (ua->has_arg && ua->arg == "gvc" && flag_v_issue_compatible)
    return;
  if (f->recv && !f->is_static_method)
    {
      VType *r = f->recv;
      std::string n = (r->decl ? r->decl->name : r->name) + "." + f->name;
      /* The official compiler says nothing of the calls that it makes
	 itself, as of str() in string conversions.  */
      stricter_rule (loc, fc.implicit_call ? Upstream::none
		     : Upstream::warning,
		     "method %qs must be called from an %<unsafe%> block",
		     n.c_str ());
    }
  else
    stricter_rule (loc, Upstream::warning,
		   "function %qs must be called from an %<unsafe%> block",
		   f->is_c ? ("C." + f->name).c_str () : f->name.c_str ());
}

/* Nor is one taken as a value outside unsafe code, which any code can call.
   The official compiler says nothing of it.  Returns false after reporting
   an error.  */

bool
unsafe_fn_value_ok (FnCtx &fc, FnInfo *f, location_t loc, Upstream priv)
{
  if (!check_visible_fn (fc, f, loc, priv))
    return false;
  if (unsafe_calls_ok (fc))
    return true;
  FnDecl *d = f->decl ? f->decl
	      : f->generic_of ? f->generic_of->decl : nullptr;
  const Attr *ua = d ? find_attr (d->attrs, "unsafe") : nullptr;
  std::string field;
  if (!ua || (ua->has_arg && ua->arg == "null"
	      && !null_in_zero (f->ret, &field, true)))
    return true;
  return !stricter_rule (loc, Upstream::none, "%qs is %<@[unsafe]%>: it can "
			 "be used as a value only in an %<unsafe%> block",
			 f->name.c_str ());
}

/* Whether E has a call of the builtin free on NAME, as free(x) or
   free(voidptr(x)).  */

static bool
frees_name (Expr *e, const std::string &name)
{
  if (!e || e->kind == E_FN_LIT)
    return false;
  if (e->kind == E_CALL && e->a && e->a->kind == E_IDENT
      && e->a->name == "free" && e->a->mod.empty () && e->args.size () == 1)
    {
      Expr *x = strip_parens (e->args[0]);
      while (x && x->kind == E_CALL && x->args.size () == 1 && x->a
	     && (x->a->kind == E_TYPE
		 || (x->a->kind == E_IDENT && x->a->name == "voidptr")))
	x = strip_parens (x->args[0]);
      if (x && x->kind == E_IDENT && x->name == name)
	return true;
    }
  if (frees_name (e->a, name) || frees_name (e->b, name)
      || frees_name (e->c, name))
    return true;
  for (Expr *x : e->args)
    if (frees_name (x, name))
      return true;
  if (e->block)
    for (Stmt *s : e->block->stmts)
      if (s && (frees_name (s->expr, name)
		|| (s->body && [&] () {
		      for (Stmt *t : s->body->stmts)
			if (t && frees_name (t->expr, name))
			  return true;
		      return false;
		    } ())))
	return true;
  return false;
}

/* Whether the method D frees its receiver itself, with the builtin free.  */

static bool
method_frees_receiver (FnDecl *d)
{
  if (!d || !d->body || d->receiver.name.empty ())
    return false;
  for (Stmt *s : d->body->stmts)
    if (s && (frees_name (s->expr, d->receiver.name)
	      || (s->body && [&] () {
		    for (Stmt *t : s->body->stmts)
		      if (t && frees_name (t->expr, d->receiver.name))
			return true;
		    return false;
		  } ())))
      return true;
  return false;
}

Value
call_fn (FnCtx &fc, FnInfo *f, Value *recv, std::vector<Expr *> &args,
	 location_t loc, VType *expected, Expr *call)
{
  if (f->is_c && !c_builtins.count (f->symbol))
    {
      if (tree t = ctfe_forbid (fc, loc, "call the C function C."
					   + f->name))
	fc.add (t);
    }
  else if (f->mod && f->mod->path == "os")
    {
      if (tree t = ctfe_forbid (fc, loc, "use the os module"))
	fc.add (t);
    }
  if (f->decl && !fc.discard)
    {
      if (f->recv && !f->is_static_method)
	{
	  VType *r = f->recv;
	  std::string rn = r->decl ? r->decl->name : r->name;
	  report_deprecation (loc, "method", rn + "." + f->name,
			      f->decl->attrs);
	}
      else if (f->is_static_method)
	report_deprecation (loc, "function", f->decl->static_type + "."
					     + f->name, f->decl->attrs);
      else
	report_deprecation (loc, "function", f->name, f->decl->attrs);
    }
  /* @[if cond ?] functions: without the condition, their calls (and the
     evaluation of their arguments) disappear.  */
  if (f->decl)
    if (const Attr *ia = find_attr (f->decl->attrs, "if"))
      if (ia->cond && !eval_comptime_cond (fc, ia->cond))
	return Value (build_empty_stmt (loc), bt.void_);
  /* Generic functions: infer or apply type arguments.  */
  if (f->is_generic && !f->generic_of)
    {
      std::vector<VType *> targs;
      if (call && !call->targs.empty ())
	{
	  /* As with the official V compiler, an explicit type argument is
	     no option or result type, but for one of a function.  */
	  for (auto *t : call->targs)
	    if (t && (t->kind == TR_OPTION || t->kind == TR_RESULT)
		&& !(t->elem && t->elem->kind == TR_FN))
	      {
		error_at (t->loc, "cannot use Option type name as concrete "
				  "type");
		return error_value ();
	      }
	  for (auto *t : call->targs)
	    targs.push_back (type_argument (fc, t));
	  /* The type arguments of a method's whole list, which repeats
	     type parameters of its receiver, `pair[T, U]` of `Box[T]`, as
	     with the official compiler: those of the receiver must be its
	     own, and the others are the method's.  */
	  if (f->decl && targs.size () > f->generic_params.size ()
	      && targs.size () == f->decl->generic_params.size ()
	      && !f->subst.empty ())
	    {
	      std::map<std::string, VType *> named;
	      for (size_t k = 0; k < targs.size (); k++)
		named[f->decl->generic_params[k]] = targs[k];
	      bool ok = true;
	      for (auto &nt : named)
		{
		  auto it = f->subst.find (nt.first);
		  if (it != f->subst.end () && it->second && nt.second
		      && unalias (it->second) != unalias (nt.second))
		    {
		      error_at (loc, "type argument %qs of %qs is not %qs, the "
				"one of its receiver", nt.second->name.c_str (),
				f->name.c_str (), it->second->name.c_str ());
		      ok = false;
		    }
		}
	      if (!ok)
		return error_value ();
	      std::vector<VType *> own;
	      for (auto &g : f->generic_params)
		{
		  auto it = named.find (g);
		  own.push_back (it != named.end () ? it->second : nullptr);
		}
	      if (std::find (own.begin (), own.end (), nullptr) == own.end ())
		targs = own;
	    }
	  /* Or those of the receiver and then the method's own,
	     `inner.next[f64, f32](x)` of `next[S]` of `Inner[T]`, as with
	     the official compiler.  */
	  VType *ru = f->recv ? unalias (f->recv) : nullptr;
	  while (ru && ru->kind == TK_PTR)
	    ru = unalias (ru->elem);
	  /* The receiver's type arguments: those of an instance, or those
	     that the method of a template has for its parameters.  */
	  std::vector<VType *> rargs;
	  if (ru && ru->generic_of)
	    rargs = ru->elems;
	  else if (ru && ru->is_generic_template)
	    for (auto &gp : ru->generic_params)
	      {
		auto it = f->subst.find (gp);
		if (it == f->subst.end () || !it->second)
		  {
		    rargs.clear ();
		    break;
		  }
		rargs.push_back (it->second);
	      }
	  if (!rargs.empty ()
	      && targs.size () == rargs.size () + f->generic_params.size ()
	      && targs.size () > f->generic_params.size ())
	    {
	      for (size_t k = 0; k < rargs.size (); k++)
		if (unalias (targs[k]) != unalias (rargs[k]))
		  {
		    error_at (loc, "type argument %qs of %qs is not %qs, the "
			      "one of its receiver", targs[k]->name.c_str (),
			      f->name.c_str (), rargs[k]->name.c_str ());
		    return error_value ();
		  }
	      targs.erase (targs.begin (), targs.begin () + rargs.size ());
	    }
	  /* The parameters of a structured receiver pattern come from the
	     receiver, before the method's own given here.  */
	  if (f->structured_recv && recv && f->decl->is_method
	      && f->n_recv_generics > 0
	      && targs.size () + f->n_recv_generics
		 == f->generic_params.size ())
	    {
	      TypeCtx ctx;
	      ctx.mod = f->mod;
	      ctx.file = f->decl->file;
	      std::map<std::string, VType *> s = f->subst;
	      for (auto &g : f->generic_params)
		s[g] = generic_param_type (g);
	      ctx.subst = &s;
	      VType *rtp = resolve_type (f->decl->receiver.type, ctx);
	      while (rtp->kind == TK_PTR)
		rtp = rtp->elem;
	      VType *rv = recv->type;
	      while (unalias (rv)->kind == TK_PTR)
		rv = unalias (rv)->elem;
	      std::map<std::string, VType *> bound;
	      unify (rtp, rv, bound);
	      std::vector<VType *> full;
	      for (size_t k = 0; k < f->n_recv_generics; k++)
		{
		  auto bt = bound.find (f->generic_params[k]);
		  if (bt == bound.end () || !bt->second)
		    break;
		  if (unalias (bt->second)->kind == TK_VOIDPTR)
		    {
		      error_at (loc, "method %<%s.%s%> cannot bind %<voidptr%> "
				"to a generic receiver pattern; cast the "
				"receiver to a concrete V type first",
				rv->name.c_str (), f->name.c_str ());
		      return error_value ();
		    }
		  full.push_back (bt->second);
		}
	      if (full.size () == f->n_recv_generics)
		{
		  full.insert (full.end (), targs.begin (), targs.end ());
		  targs = full;
		}
	    }
	  /* Receiver generic arguments come first for methods.  */
	  if (targs.size () < f->generic_params.size () && !f->subst.empty ())
	    {
	      std::vector<VType *> full;
	      for (auto &g : f->generic_params)
		if (f->subst.count (g))
		  full.push_back (f->subst[g]);
	      for (auto *t : targs)
		full.push_back (t);
	      targs = full;
	    }
	}
      else
	{
	  std::map<std::string, VType *> inferred = f->subst;
	  /* The parameters of a structured receiver pattern come from the
	     pattern, not from the struct's own type arguments.  */
	  if (f->structured_recv)
	    inferred.clear ();
	  std::vector<VType *> ps = generic_param_types (f);
	  if (recv && f->recv && f->decl->is_method)
	    {
	      /* Infer from the receiver.  */
	      TypeCtx ctx;
	      ctx.mod = f->mod;
	      ctx.file = f->decl->file;
	      /* The type arguments of a generic receiver that the method of
		 its instance has, and the method's own parameters.  */
	      std::map<std::string, VType *> s = f->subst;
	      for (auto &g : f->generic_params)
		s[g] = generic_param_type (g);
	      ctx.subst = &s;
	      VType *rtp = resolve_type (f->decl->receiver.type, ctx);
	      if (rtp->kind == TK_PTR)
		rtp = rtp->elem;
	      VType *rv = recv->type;
	      while (unalias (rv)->kind == TK_PTR)
		rv = unalias (rv)->elem;
	      unify (rtp, rv, inferred);
	      /* As with the official V compiler, a raw voidptr does not bind
		 to the parameters of a structured receiver pattern.  */
	      if (f->structured_recv)
		for (size_t k = 0; k < f->n_recv_generics
				   && k < f->generic_params.size (); k++)
		  {
		    auto bt = inferred.find (f->generic_params[k]);
		    if (bt != inferred.end () && bt->second
			&& unalias (bt->second)->kind == TK_VOIDPTR)
		      {
			error_at (loc, "method %<%s.%s%> cannot bind %<voidptr%> "
				  "to a generic receiver pattern; cast the "
				  "receiver to a concrete V type first",
				  rv->name.c_str (), f->name.c_str ());
			return error_value ();
		      }
		  }
	    }
	  /* The untyped number literals passed for each type parameter, a
	     float one before an integer one.  */
	  std::map<std::string, VType *> lits;
	  /* The types that references given to `mut value T` give T, after
	     what the function literals give it, which say whether T is the
	     reference, as `fn (mut value &T)` does.  */
	  std::vector<std::pair<VType *, VType *> > deref_muts;
	  for (size_t i = 0; i < args.size () && i < ps.size (); i++)
	    {
	      if (!type_has_generic (ps[i]))
		continue;
	      VType *want = nullptr;
	      Expr *a = args[i];
	      if (a->kind == E_SPREAD)
		a = a->a;
	      /* A `mut value T` of a generic T takes the value that a
		 reference refers to, `mut &value` and `mut ref`, whose type
		 T is, as with the official V compiler.  */
	      bool mut_generic = i < f->param_mut.size () && f->param_mut[i]
				 && ps[i]->kind == TK_GENERIC && a->is_mut;
	      /* The fields given to a struct of type parameters, `f(value:
		 42)` of `fn f[U](box Box[U])`, give them their types, as V's
		 documentation has it.  */
	      /* Fields given by name after left out options, which go to
		 the struct of the last parameter (see lower_args).  */
	      if (a->kind == E_STRUCT_INIT && !a->type
		  && unalias (ps[i])->kind == TK_OPTION)
		continue;
	      VType *st = unalias (ps[i]);
	      if (f->variadic && i + 1 == ps.size () && st->kind == TK_ARRAY)
		st = unalias (st->elem);
	      while (st->kind == TK_PTR && st->elem)
		st = unalias (st->elem);
	      /* The fields given for a type parameter make an anonymous struct
		 of it, as with the official compiler.  */
	      if (a->kind == E_STRUCT_INIT && !a->type && !a->positional
		  && !a->names.empty () && st->kind == TK_GENERIC)
		{
		  TypeRef *ar = new TypeRef ();
		  ar->kind = TR_ANON_STRUCT;
		  ar->loc = a->loc;
		  a->type = ar;
		}
	      if (a->kind == E_STRUCT_INIT && !a->type
		  && st->kind == TK_STRUCT)
		{
		  resolve_struct (st);
		  for (size_t k = 0; k < a->names.size () && k < a->args.size ();
		       k++)
		    for (auto &fi : st->st->fields)
		      {
			if (fi.name != a->names[k] || !type_has_generic (fi.type))
			  continue;
			fc.push_stmts ();
			Value fv = lower_expr (fc, a->args[k], nullptr);
			fc.pop_stmts ();
			if (!fv.ok ())
			  continue;
			if (fi.type->kind == TK_GENERIC
			    && (fv.type->kind == TK_INT_LIT
				|| fv.type->kind == TK_FLOAT_LIT))
			  {
			    VType *&l = lits[fi.type->name];
			    if (!l || fv.type->kind == TK_FLOAT_LIT)
			      l = fv.type;
			  }
			else
			  unify (fi.type, fv.type, inferred);
		      }
		  continue;
		}
	      /* A shared argument is passed as its block: what it holds,
		 which nothing needs to lock here, gives its type.  */
	      if (a->is_shared)
		{
		  tree blk;
		  std::string sname;
		  VType *sht = nullptr;
		  fc.push_stmts ();
		  bool found = shared_block (fc, strip_parens (a), &blk, &sname,
					     &sht);
		  fc.pop_stmts ();
		  if (found && sht)
		    {
		      VType *pt = unalias (ps[i])->kind == TK_SHARED
				  ? unalias (ps[i])->elem : ps[i];
		      unify (pt, unalias (sht)->kind == TK_SHARED
				 ? unalias (sht)->elem : sht, inferred);
		      continue;
		    }
		}
	      fc.push_stmts ();
	      Value v;
	      if (a->kind == E_FN_LIT || a->kind == E_LAMBDA)
		v = Value ();
	      /* A generic function given for a function, which takes its
		 type arguments from the parameter once the others give
		 them.  */
	      else if ((strip_parens (a)->kind == E_IDENT
			|| strip_parens (a)->kind == E_SELECTOR)
		       && unalias (f->variadic && i + 1 == ps.size ()
				   && args[i]->kind != E_SPREAD
				   && unalias (ps[i])->kind == TK_ARRAY
				   ? unalias (ps[i])->elem : ps[i])->kind
			  == TK_FN
		       && !expr_type_quiet (fc, a))
		v = Value ();
	      /* A call of a generic function that its arguments do not give
		 the type arguments, which the type that the parameter turns
		 out to have does then, as with the official compiler.  */
	      else if (generic_call_p (fc, a))
		{
		  VType *qt = expr_type_quiet (fc, a);
		  if (qt)
		    v = Value (integer_zero_node, qt);
		}
	      else
		v = lower_expr (fc, a, want);
	      fc.pop_stmts ();
	      if (v.ok ())
		{
		  VType *pt = ps[i];
		  if (f->variadic && i + 1 == ps.size ()
		      && args[i]->kind != E_SPREAD)
		    pt = unalias (pt)->elem;
		  if (pt->kind == TK_GENERIC
		      && unalias (v.type)->kind == TK_NONE)
		    {
		      error_at (a->loc, "cannot use %<none%> as generic "
				"argument");
		      return error_value ();
		    }
		  VType *at = issue_arith_type (a, v.type);
		  /* nil is a voidptr, as with the official compiler.  */
		  if (pt->kind == TK_GENERIC && unalias (at)->kind == TK_NIL)
		    at = bt.voidptr;
		  /* A `mut value T` parameter that is passed on keeps its T,
		     a reference too, as with the official compiler.  */
		  Expr *ma = strip_parens (a);
		  LocalVar *mlv = ma->kind == E_IDENT
				  ? fc.lookup_var (ma->name) : nullptr;
		  if (mut_generic && unalias (at)->kind == TK_PTR
		      && !(mlv && mlv->is_generic_mut))
		    {
		      deref_muts.push_back (std::make_pair (pt,
							    unalias (at)->elem));
		      continue;
		    }
		  if (pt->kind == TK_GENERIC
		      && (at->kind == TK_INT_LIT || at->kind == TK_FLOAT_LIT))
		    {
		      VType *&l = lits[pt->name];
		      if (!l || at->kind == TK_FLOAT_LIT)
			l = at;
		    }
		  else
		    unify (pt, at, inferred);
		}
	    }
	  /* As with the official compiler, literals give a type parameter its
	     type only where no typed argument does: `f64` where one of them is
	     a float, else `int`, or the payload type of the option expected of
	     a declared option result, as V's documentation has it.  */
	  for (auto &l : lits)
	    if (!inferred.count (l.first))
	      {
		VType *t = l.second->kind == TK_FLOAT_LIT ? bt.f64 : bt.int_;
		if (expected && unalias (f->ret)->kind == TK_OPTION
		    && unalias (expected)->kind == TK_OPTION)
		  {
		    std::map<std::string, VType *> ctx;
		    unify (unalias (f->ret)->elem, unalias (expected)->elem, ctx);
		    auto it = ctx.find (l.first);
		    VType *u = it != ctx.end () ? unalias (it->second) : nullptr;
		    if (u && (u->kind == TK_FLOAT
			      || (u->kind == TK_INT
				  && l.second->kind == TK_INT_LIT)))
		      t = it->second;
		  }
		inferred[l.first] = t;
	      }
	  /* Then from the function literals and lambdas, whose parameter
	     types the other arguments settle.  */
	  for (size_t i = 0; i < args.size () && i < ps.size (); i++)
	    {
	      Expr *a = args[i];
	      if ((a->kind != E_FN_LIT && a->kind != E_LAMBDA)
		  || !type_has_generic (ps[i]))
		continue;
	      VType *pt = unalias (ps[i]);
	      /* A function literal for a parameter of a type parameter: the
		 type of the literal, which needs no other.  */
	      if (pt->kind == TK_GENERIC && a->kind == E_FN_LIT
		  && a->fn->generic_params.empty ())
		{
		  if (VType *at = fn_arg_type (fc, a, nullptr))
		    unify (pt, at, inferred);
		  continue;
		}
	      /* So is one for a generic sum with a variant of a function
		 type, `T | fn () T`.  */
	      if (pt->kind == TK_SUM && pt->generic_of && a->kind == E_FN_LIT
		  && a->fn->generic_params.empty ())
		{
		  if (VType *at = fn_arg_type (fc, a, nullptr))
		    unify (pt, at, inferred);
		  continue;
		}
	      VType *want = unalias (substitute (pt, inferred));
	      if (pt->kind != TK_FN || want->kind != TK_FN)
		continue;
	      VType *at = fn_arg_type (fc, a, want);
	      if (at)
		unify (pt, at, inferred);
	    }
	  for (auto &dm : deref_muts)
	    unify (dm.first, dm.second, inferred);
	  if (f->variadic && args.size () > ps.size ())
	    ;
	  /* Infer from the expected return type.  */
	  if (expected)
	    unify (f->ret, expected, inferred);
	  for (auto &g : f->generic_params)
	    {
	      auto it = inferred.find (g);
	      if (it == inferred.end ())
		{
		  error_at (loc, "cannot infer the generic parameter %qs of "
				 "%qs", g.c_str (), f->name.c_str ());
		  return error_value ();
		}
	      targs.push_back (it->second);
	    }
	}
      FnInfo *inst = instantiate_fn (f, targs, loc);
      if (!inst)
	return error_value ();
      f = inst;
      fc.last_instance = inst;
    }
  resolve_fn (f);
  if (f->is_c)
    {
      if (f->ret && unknown_c_layout (f->ret, loc))
	return error_value ();
      for (VType *p : f->params)
	if (p && unknown_c_layout (p, loc))
	  return error_value ();
    }
  before_vinit_check_call (fc, f, loc);
  check_unsafe_call (fc, f, loc, private_call_upstream (f, recv));
  tree fndecl = get_fn_decl (f);
  vec<tree, va_gc> *av = NULL;
  if (f->recv && !f->is_static_method)
    {
      if (!recv)
	{
	  /* Type.method(recv, args): as with the official compiler, a type
	     only gives its method as a value, which then is called.  */
	  error_at (loc, "unknown function: %s.%s; %<%s.%s%> is a method, "
		    "which is called on a value, or through %<f := %s.%s%>",
		    f->recv->name.c_str (), f->name.c_str (),
		    f->recv->name.c_str (), f->name.c_str (),
		    f->recv->name.c_str (), f->name.c_str ());
	  return error_value ();
	}
      /* A mut method may replace what its receiver holds.  */
      if (f->recv_mut && call && call->a && call->a->kind == E_SELECTOR)
	invalidate_casts (fc, call->a->a,
			  unalias (f->recv)->kind == TK_SUM
			  || unalias (f->recv)->kind == TK_IFACE);
      std::vector<std::string> path;
      VType *on = nullptr;
      VType *rt0 = recv->type;
      while (unalias (rt0)->kind == TK_PTR)
	rt0 = unalias (rt0)->elem;
      FnInfo *probe = find_method (rt0, f->decl ? f->decl->name : f->name,
				   &on, &path);
      if (probe != f && (!f->generic_of || probe != f->generic_of))
	path.clear ();
      /* As V's documentation has it, a free() method that frees its
	 receiver itself, called on a named value on the stack, frees a
	 shallow copy of it on the heap.  So does one called on a value that
	 is on the heap only because a reference to it may outlive it.  */
      Expr *rx = call && call->a && call->a->kind == E_SELECTOR
		 ? strip_parens (call->a->a) : nullptr;
      LocalVar *rlv = rx && rx->kind == E_IDENT ? fc.lookup_var (rx->name)
		      : nullptr;
      if (f->recv_mut && f->decl && f->decl->name == "free" && rlv
	  && !rlv->is_param && !rlv->is_mut_param
	  && unalias (recv->type)->kind == TK_STRUCT
	  && (!rlv->is_ref
	      || (!rlv->captured && unalias (recv->type)->st
		  && !unalias (recv->type)->st->is_heap))
	  && method_frees_receiver (f->decl))
	{
	  Value rv = *recv;
	  rv.lvalue = false;
	  vec_safe_push (av, fold_convert (build_pointer_type
					     (gcc_type (f->recv)),
					   heap_box (fc, rv).t));
	  if (!lower_args (fc, f, args, loc, av))
	    return error_value ();
	  return finish_call (f, fndecl, av, loc);
	}
      /* A shared receiver is the shared block itself.  */
      tree ra = f->recv_shared && unalias (recv->type)->kind == TK_SHARED
		? recv->t : receiver_arg (fc, f, *recv, loc, path);
      if (ra == error_mark_node)
	return error_value ();
      vec_safe_push (av, ra);
    }
  if (!lower_args (fc, f, args, loc, av))
    return error_value ();
  return finish_call (f, fndecl, av, loc);
}

Value
call_method_value (FnCtx &fc, FnInfo *f, Value recv, std::vector<Value> args,
		   location_t loc)
{
  if (f->is_generic && !f->generic_of)
    {
      /* Methods of generic receivers: infer from the receiver.  */
      std::map<std::string, VType *> inferred = f->subst;
      TypeCtx ctx;
      ctx.mod = f->mod;
      ctx.file = f->decl->file;
      std::map<std::string, VType *> s;
      for (auto &g : f->generic_params)
	s[g] = generic_param_type (g);
      ctx.subst = &s;
      VType *rtp = resolve_type (f->decl->receiver.type, ctx);
      if (rtp->kind == TK_PTR)
	rtp = rtp->elem;
      VType *rv = recv.type;
      while (unalias (rv)->kind == TK_PTR)
	rv = unalias (rv)->elem;
      unify (rtp, rv, inferred);
      std::vector<VType *> targs;
      for (auto &g : f->generic_params)
	{
	  if (!inferred.count (g))
	    {
	      error_at (loc, "cannot infer %qs", g.c_str ());
	      return error_value ();
	    }
	  targs.push_back (inferred[g]);
	}
      f = instantiate_fn (f, targs, loc);
      if (!f)
	return error_value ();
    }
  resolve_fn (f);
  before_vinit_check_call (fc, f, loc);
  VType *rt0 = recv.type;
  while (unalias (rt0)->kind == TK_PTR)
    rt0 = unalias (rt0)->elem;
  check_unsafe_call (fc, f, loc, private_call_upstream (f, &recv));
  tree fndecl = get_fn_decl (f);
  vec<tree, va_gc> *av = NULL;
  std::vector<std::string> path;
  FnInfo *probe = find_method (rt0, f->decl ? f->decl->name : f->name,
			       nullptr, &path);
  if (probe != f && (!f->generic_of || probe != f->generic_of))
    path.clear ();
  tree ra = receiver_arg (fc, f, recv, loc, path);
  if (ra == error_mark_node)
    return error_value ();
  vec_safe_push (av, ra);
  if (args.size () != f->params.size ())
    {
      error_at (loc, "%qs expects %u arguments, but got %u", f->name.c_str (),
		(unsigned) f->params.size (), (unsigned) args.size ());
      return error_value ();
    }
  for (size_t i = 0; i < args.size (); i++)
    {
      if (f->param_mut[i] && !args[i].mut_opt
	  && unalias (args[i].type) != unalias (f->params[i]))
	{
	  error_at (loc, "cannot use %qs as %<mut %s%> argument of %qs",
		    args[i].type->name.c_str (),
		    f->params[i]->name.c_str (), f->name.c_str ());
	  return error_value ();
	}
      if (f->param_mut[i])
	{
	  vec_safe_push (av, args[i].mut_opt
			     ? fold_convert (build_pointer_type
					       (gcc_type (f->params[i])),
					     args[i].mut_opt)
			     : addr_of (fc, args[i]));
	  continue;
	}
      Value c = convert_to (fc, args[i], f->params[i], loc, "argument");
      if (!c.ok ())
	return error_value ();
      vec_safe_push (av, c.t);
    }
  return finish_call (f, fndecl, av, loc);
}

/* Whether E is a call of a generic function, which may propagate what it
   returns, without type arguments.  */

bool
generic_call_p (FnCtx &fc, Expr *e)
{
  e = strip_parens (e);
  while (e && e->kind == E_OR)
    e = strip_parens (e->a);
  if (!e || e->kind != E_CALL || !e->a || !e->targs.empty ()
      || !e->a->targs.empty () || !fc.mod)
    return false;
  /* A method with type parameters of its own.  */
  if (e->a->kind == E_SELECTOR && e->a->a
      && comp.generic_methods.count (e->a->name))
    {
      VType *rt = expr_type_quiet (fc, e->a->a);
      while (rt && unalias (rt)->kind == TK_PTR)
	rt = unalias (rt)->elem;
      FnInfo *m = rt ? find_method (rt, e->a->name, nullptr) : nullptr;
      return m && m->is_generic && !m->generic_of;
    }
  if (e->a->kind != E_IDENT || fc.lookup_var (e->a->name))
    return false;
  auto it = fc.mod->fns.find (e->a->name);
  return it != fc.mod->fns.end () && it->second && it->second->is_generic
	 && !it->second->generic_of;
}

/* Call a function value.  */

static Value
call_fn_value (FnCtx &fc, Value fv, std::vector<Expr *> &args,
	       location_t loc, bool literal = false)
{
  VType *ft = unalias (fv.type);
  /* As with the official compiler, only a function literal called where
     it is written takes shared arguments.  */
  if (!literal && ft->kind == TK_FN)
    for (size_t i = 0; i < args.size (); i++)
      if (args[i] && args[i]->is_shared)
	{
	  VType *pt = i < ft->params.size () ? unalias (ft->params[i])
						: nullptr;
	  if (pt && pt->kind == TK_SHARED && pt->elem)
	    pt = pt->elem;
	  error_at (args[i]->loc, "cannot use explicit shared argument as "
		    "argument %u to a function value; expected %qs",
		    (unsigned) i + 1, pt ? pt->name.c_str () : "?");
	  return error_value ();
	}
  /* As with the official compiler, a reference to a function is not
     called as it is.  */
  if (ft->kind == TK_PTR && ft->elem && unalias (ft->elem)->kind == TK_FN)
    {
      error_at (loc, "function pointer must be undereferenced first");
      return error_value ();
    }
  if (ft->kind != TK_FN)
    {
      error_at (loc, "cannot call a value of type %qs", fv.type->name.c_str ());
      return error_value ();
    }
  before_vinit_check_indirect (fc, loc, "a function value");
  FnInfo tmp;
  tmp.name = "function value";
  tmp.params = ft->params;
  tmp.param_mut = ft->param_mut;
  tmp.ret = ft->ret;
  tmp.variadic = ft->variadic;
  tmp.c_variadic = ft->c_variadic;
  tmp.resolved = true;
  vec<tree, va_gc> *av = NULL;
  tree f = save_to_tmp (fc, fv.t);
  if (!lower_args (fc, &tmp, args, loc, av))
    return error_value ();
  if (!literal && !flag_v_issue_compatible && fc.unsafe_depth == 0
      && TREE_CODE (tree_strip_nop_conversions (f)) != ADDR_EXPR)
    fc.add (build3 (COND_EXPR, void_type_node,
		    build2 (EQ_EXPR, boolean_type_node, f,
			    build_zero_cst (TREE_TYPE (f))),
		    build_panic ("call of a null function value", loc),
		    build_empty_stmt (loc)));
  tree call = build_call_vec_v (f, av);
  SET_EXPR_LOCATION (call, loc);
  return Value (call, ft->ret);
}

/* A copy of the array D of elements ET, of type TYPE, whose nested arrays
   are copies too, as the official compiler's clone() makes them.  */

Value
clone_array_deep (Value d, VType *et, VType *type)
{
  int depth = 0;
  std::string k;
  for (VType *x = unalias (et); x; x = unalias (x->elem))
    {
      if (x->kind == TK_STRING)
	k += 's';
      if (x->kind != TK_ARRAY)
	break;
      k += 'a';
      depth++;
    }
  if (depth == 0)
    return Value (build_call_n (rt ("__v_array_clone"), 2, d.t,
				elem_size_tree (et)), type);
  return Value (build_call_n (rt ("__v_array_clone_depth"), 4, d.t,
			      elem_size_tree (et), isize_cst (depth),
			      build_string_literal (k.size () + 1, k.c_str ())),
		type);
}

/* As with the official compiler, a char, which C may make of anything, is
   printed only by its address or as an integer: an error for the value V
   given to the printing builtin NAME.  */

static bool
refuse_char_print (Value v, const char *name, location_t loc)
{
  if (v.type && v.type == bt.char_)
    {
      error_at (loc, "%qs cannot print type %<char%> directly, print its "
		"address or cast it to an integer instead", name);
      return true;
    }
  return false;
}

Value
lower_print (FnCtx &fc, Expr *e, int fd, bool nl)
{
  tree s;
  if (e->args.empty ())
    s = build_v_string ("");
  else
    {
      if (e->args.size () > 1)
	{
	  error_at (e->loc, "%qs takes one argument",
		    expr_to_string (e->a).c_str ());
	  return error_value ();
	}
      if (refuse_unlocked_read (fc, e->args[0], "used as non-mut argument "
				"to print"))
	return error_value ();
      Value v = lower_print_operand (fc, e->args[0]);
      if (!v.ok ())
	return v;
      if (refuse_char_print (v, fd == 1 ? (nl ? "println" : "print")
				 : (nl ? "eprintln" : "eprint"), e->loc))
	return error_value ();
      Value str = to_string (fc, v, e->args[0]->loc);
      if (!str.ok ())
	return str;
      s = str.t;
      /* As V's documentation has it, a value that a smart cast narrows
	 from an interface is a reference to what it holds, which prints
	 after `&`, as with the official compiler.  */
      LocalVar *lv = v_printed_var (fc, v);
      if ((iface_narrowed_p (fc, e->args[0]) && fc.uncast_path.empty ())
	  /* The official compiler does so for a `mut` parameter that is a
	     fixed array too.  */
	  || (flag_v_issue_compatible && v.mut_ref && lv && lv->is_param
	      && unalias (v.type)->kind == TK_FIXED))
	s = build_call_n (rt ("__v_string_concat"), 2, build_v_string ("&"),
			  s);
    }
  return Value (build_call_n (rt ("__v_print"), 3, s,
			      build_int_cst (integer_type_node, fd),
			      build_int_cst (integer_type_node, nl)),
		bt.void_);
}

FnInfo *
find_fn_named (FnCtx &fc, const std::string &name)
{
  if (fc.mod)
    {
      auto it = fc.mod->fns.find (name);
      if (it != fc.mod->fns.end ())
	return it->second;
    }
  if (fc.file)
    {
      FileScope &fs = file_scope (fc.file);
      import_symbol (fs, name);
      auto it = fs.symbols.find (name);
      if (it != fs.symbols.end ())
	{
	  auto jt = it->second.first->fns.find (name);
	  if (jt != it->second.first->fns.end ())
	    return jt->second;
	}
    }
  if (comp.builtin)
    {
      auto it = comp.builtin->fns.find (name);
      if (it != comp.builtin->fns.end ())
	return it->second;
    }
  return nullptr;
}

static Value
lower_builtin_fn (FnCtx &fc, Expr *e, const std::string &name, bool *handled)
{
  *handled = true;
  if (name == "println" || name == "print" || name == "eprintln"
      || name == "eprint")
    if (tree t = ctfe_forbid (fc, e->loc, "print"))
      fc.add (t);
  if (name == "println")
    return lower_print (fc, e, 1, true);
  if (name == "print")
    return lower_print (fc, e, 1, false);
  if (name == "eprintln")
    return lower_print (fc, e, 2, true);
  if (name == "eprint")
    return lower_print (fc, e, 2, false);
  if (name == "panic")
    {
      if (e->args.size () != 1)
	{
	  error_at (e->loc, "%<panic%> takes one argument");
	  return error_value ();
	}
      Value v = lower_expr (fc, e->args[0], bt.string);
      if (!v.ok ())
	return v;
      Value s = to_string (fc, v, e->loc);
      if (!s.ok ())
	return s;
      /* The report shows where panic() was called.  */
      Value r (build_call_n (rt ("__v_panic_at"), 4, s.t,
			     build_v_string (loc_file (e->loc)),
			     isize_cst (loc_line (e->loc)),
			     build_v_string (fn_display_name (fc) + "()")),
	       bt.void_);
      SET_EXPR_LOCATION (r.t, e->loc);
      r.noreturn = true;
      return r;
    }
  if (name == "exit")
    {
      if (e->args.size () != 1)
	{
	  error_at (e->loc, "%<exit%> takes one argument");
	  return error_value ();
	}
      Value v = lower_expr (fc, e->args[0], bt.int_);
      v = convert_to (fc, v, bt.int_, e->loc);
      if (!v.ok ())
	return v;
      Value r (build_call_n (rt ("__v_exit"), 1,
			     fold_convert (integer_type_node, v.t)), bt.void_);
      r.noreturn = true;
      return r;
    }
  if (name == "isnil")
    {
      /* Its argument is that of any function that takes a voidptr.  */
      FnInfo tmp;
      tmp.name = name;
      tmp.params.push_back (bt.voidptr);
      tmp.param_mut.push_back (false);
      tmp.ret = bt.bool_;
      tmp.resolved = true;
      vec<tree, va_gc> *av = NULL;
      if (!lower_args (fc, &tmp, e->args, e->loc, av))
	return error_value ();
      return Value (build2 (EQ_EXPR, boolean_type_node, (*av)[0],
			    null_pointer_node), bt.bool_);
    }
  if (name == "copy")
    {
      if (e->args.size () != 2)
	{
	  error_at (e->loc, "%<copy%> takes two arguments");
	  return error_value ();
	}
      Value dst = is_slice_expr (e->args[0])
		  ? lower_slice_view (fc, e->args[0])
		  : lower_lvalue (fc, e->args[0]);
      Value src = lower_expr (fc, e->args[1]);
      if (!dst.ok () || !src.ok ())
	return error_value ();
      while (unalias (dst.type)->kind == TK_PTR)
	dst = deref (dst);
      auto data_len = [&] (Value v, tree *data, tree *len, VType **et) {
	VType *t = unalias (v.type);
	if (t->kind == TK_FIXED)
	  {
	    *data = fold_convert (ptr_type_node, addr_of (fc, v));
	    *len = isize_cst (t->len);
	    *et = t->elem;
	    return true;
	  }
	if (t->kind == TK_ARRAY)
	  {
	    tree a = save_to_tmp (fc, v.t);
	    *data = arr_field (a, "data");
	    *len = arr_field (a, "len");
	    *et = t->elem;
	    return true;
	  }
	if (t->kind == TK_STRING)
	  {
	    tree s = save_to_tmp (fc, v.t);
	    *data = fold_convert (ptr_type_node, str_field (s, "str"));
	    *len = str_field (s, "len");
	    *et = bt.u8;
	    return true;
	  }
	return false;
      };
      tree dd, dl, sd, sl;
      VType *de, *se;
      if (!data_len (dst, &dd, &dl, &de) || !data_len (src, &sd, &sl, &se))
	{
	  error_at (e->loc, "%<copy%> needs arrays");
	  return error_value ();
	}
      return Value (build_call_n (rt ("__v_copy"), 5, dd, dl, sd, sl,
				  elem_size_tree (de)), bt.int_);
    }
  if (name == "recover")
    {
      /* recover() stops a panic only when called directly in a defer
	 that runs because of the panic (see begin_recover).  */
      VType *ot = option_of (bt.string);
      if (!fc.in_defer || !fc.recover_fn)
	return option_none (ot);
      tree msg = fc.make_var (gcc_type (bt.string));
      tree res = fc.make_var (gcc_type (ot));
      tree call = build_call_n (rt ("__v_recover"), 2, fc.unwinding_var,
				build_fold_addr_expr (msg));
      tree yes = alloc_stmt_list ();
      append_to_statement_list_force
	(build2 (MODIFY_EXPR, boolean_type_node, fc.recovered_var,
		 boolean_true_node), &yes);
      Value some = wrap_option (fc, Value (msg, bt.string), ot, e->loc);
      append_to_statement_list_force
	(build2 (MODIFY_EXPR, TREE_TYPE (res), res, some.t), &yes);
      tree no = build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			option_none (ot).t);
      fc.add (build3 (COND_EXPR, void_type_node,
		      fold_convert (boolean_type_node, call), yes, no));
      return Value (res, ot);
    }
  if (name == "print_backtrace" && e->args.empty ())
    return Value (build_call_n (rt ("__v_print_backtrace"), 1,
				isize_cst (0)), bt.void_);
  *handled = false;
  return error_value ();
}

static Value lower_call_1 (FnCtx &fc, Expr *e, VType *expected);

/* Lower the call E, and after it, what its `mut` arguments that are
   options get (see mut_opt_address).  */

Value
lower_call (FnCtx &fc, Expr *e, VType *expected)
{
  OtherPlaces others (fc);
  size_t pending = fc.after_call.size ();
  std::vector<Expr *> called;
  called_closure_var (fc, e, called);
  Value r = lower_call_1 (fc, e, expected);
  for (Expr *x : called)
    fc.closure_sites.erase (x);
  if (fc.after_call.size () > pending)
    {
      if (r.ok () && !r.noreturn)
	{
	  if (VOID_TYPE_P (TREE_TYPE (r.t)))
	    {
	      fc.add (r.t);
	      r.t = build_empty_stmt (e->loc);
	    }
	  else if (r.lvalue && !DECL_P (r.t))
	    r.t = build_simple_mem_ref (save_to_tmp (fc, addr_of (fc, r)));
	  else
	    r.t = save_to_tmp (fc, r.t);
	  for (size_t i = pending; i < fc.after_call.size (); i++)
	    fc.add (fc.after_call[i]);
	}
      fc.after_call.resize (pending);
    }
  auto site = fc.closure_sites.find (e);
  if (site != fc.closure_sites.end () && r.ok () && !r.noreturn && r.type
      && unalias (r.type)->kind == TK_FN)
    {
      r.t = save_to_tmp (fc, r.t);
      fc.add (build2 (MODIFY_EXPR, ptr_type_node, site->second,
		      fold_convert (ptr_type_node, r.t)));
    }
  return r;
}

static Value
lower_call_1 (FnCtx &fc, Expr *e, VType *expected)
{
  Expr *callee = e->a;
  location_t loc = e->loc;
  /* A function that returns a type only runs while compiling.  */
  {
    Module *tm = nullptr;
    if (callee->kind == E_IDENT && !fc.lookup_var (callee->name))
      tm = fc.mod;
    else if (callee->kind == E_SELECTOR && callee->a
	     && callee->a->kind == E_IDENT && fc.file
	     && !fc.lookup_var (callee->a->name))
      {
	FileScope &fs = file_scope (fc.file);
	auto it = fs.aliases.find (callee->a->name);
	if (it != fs.aliases.end ())
	  tm = it->second;
      }
    if (tm && tm->type_fns.count (callee->name))
      {
	error_at (loc, "%qs returns a type, and can only be called while "
		  "compiling, as the type %<$comptime(%s(...))%>",
		  callee->name.c_str (), expr_to_string (callee).c_str ());
	return error_value ();
      }
  }
  /* `(&f)()` of a function calls it, as in C, as with the official
     compiler.  */
  {
    Expr *x = strip_parens (callee);
    if (x && x->kind == E_PREFIX && x->op == T_AMP && x->a)
      {
	Expr *f = strip_parens (x->a);
	if (f->kind == E_IDENT && !fc.lookup_var (f->name) && fc.mod
	    && !find_global (fc.mod, f->name) && !find_const (fc.mod, f->name))
	  {
	    VType *ft = expr_type_quiet (fc, f);
	    if (ft && unalias (ft)->kind == TK_FN)
	      callee = e->a = f;
	  }
      }
  }
  /* The official compiler takes a C string literal that is called for the
     string.  */
  if (callee->kind == E_STRING && callee->str_kind == 'c'
      && e->args.empty ())
    {
      Expr *s = new Expr (*callee);
      s->str_kind = 0;
      return lower_expr (fc, s, expected);
    }
  /* The official compiler has a call of a name alone in a method of a
     generic type call the method of its receiver that has the name.  */
  if (flag_v_issue_compatible && callee->kind == E_IDENT
      && !fc.subst.empty () && fc.fn && fc.fn->decl && fc.fn->recv
      && !fc.fn->is_static_method)
    {
      const std::string &rn = fc.fn->decl->receiver.name;
      if (!rn.empty () && rn != "_" && !fc.lookup_var (callee->name)
	  && fc.lookup_var (rn)
	  && find_method (fc.fn->recv, callee->name, nullptr))
	{
	  Expr *r = new_expr (E_IDENT, callee->loc);
	  r->name = rn;
	  Expr *s = new Expr (*callee);
	  s->kind = E_SELECTOR;
	  s->a = r;
	  Expr *c = new Expr (*e);
	  c->a = s;
	  return lower_call (fc, c, expected);
	}
    }
  if (!cast_call_p (fc, e))
    for (Expr *arg : e->args)
      mark_call_borrow (fc, arg);
  /* obj.$m(...) of the variable of a `$for m in T.methods` loop, or of
     an immutable local of a method's name known at compile time, as with
     the official compiler.  */
  FnInfo *named_method = nullptr;
  if (callee->kind == E_COMPTIME_SELECTOR && !callee->b
      && !(fc.ct.count (callee->name)
	   && fc.ct[callee->name].kind == "method")
      && callee->name != "method")
    {
      Expr id;
      id.kind = E_IDENT;
      id.name = callee->name;
      id.loc = callee->loc;
      std::string mname;
      if (!fc.ct.count (callee->name) && comptime_string (fc, &id, mname))
	{
	  VType *rt = expr_type_quiet (fc, callee->a);
	  named_method = rt ? find_method (rt, mname, nullptr, nullptr)
			    : nullptr;
	  if (!named_method)
	    {
	      error_at (loc, "type %qs has no method %qs",
			rt ? rt->name.c_str () : "?", mname.c_str ());
	      return error_value ();
	    }
	}
    }
  if (callee->kind == E_COMPTIME_SELECTOR && !callee->b
      && (named_method || callee->name == "method"
	  || (fc.ct.count (callee->name)
	      && fc.ct[callee->name].kind == "method")))
    {
      FnInfo *m = named_method;
      if (!m && fc.ct.count (callee->name))
	m = fc.ct[callee->name].method;
      if (!m)
	for (auto &kv : fc.ct)
	  if (kv.second.kind == "method")
	    m = kv.second.method;
      if (!m)
	{
	  error_at (loc, "%<$method%> outside of a %<$for%> loop over methods");
	  return error_value ();
	}
      Value recv = lower_lvalue (fc, callee->a);
      if (!recv.ok ())
	return recv;
      recv.reflected = true;
      /* As V's documentation has it, `...args` after the arguments that
	 a reflected method takes supplies none, as the official compiler
	 has it.  */
      resolve_fn (m);
      if (!e->args.empty () && e->args.back ()->kind == E_SPREAD
	  && !m->variadic && e->args.size () == m->params.size () + 1)
	{
	  std::vector<Expr *> margs (e->args.begin (), e->args.end () - 1);
	  return call_fn (fc, m, &recv, margs, loc, expected, e);
	}
      /* A call that the method cannot take, in a branch of an `if` that
	 tests the method's number of parameters: left out.  */
      if (fc.arity_guard > 0 && !m->variadic)
	{
	  size_t na = e->args.size ();
	  bool spread = na && e->args.back ()->kind == E_SPREAD;
	  size_t given = spread ? na - 1 : na;
	  size_t np = m->params.size (), need = np;
	  while (need > 0 && unalias (m->params[need - 1])->kind == TK_OPTION)
	    need--;
	  if (given > np || (!spread && given < need))
	    return Value (build_empty_stmt (loc), bt.void_);
	}
      fc.reflected_call = true;
      Value r = call_fn (fc, m, &recv, e->args, loc, expected, e);
      fc.reflected_call = false;
      return r;
    }
  /* Casts: T(x).  */
  {
    VType *t = nullptr;
    if (!e->targs.empty () && callee->targs.empty ()
	&& (callee->kind == E_IDENT || callee->kind == E_SELECTOR))
      callee->targs = e->targs;
    bool local = callee->kind == E_IDENT && fc.lookup_var (callee->name);
    if (!local && is_type_name_expr (fc, callee, &t) && t && !is_error (t))
      {
	if (e->args.size () != 1)
	  {
	    /* As with the official V compiler: T() is no zero value.  */
	    if (e->args.empty ())
	      error_at (loc, "type cast %<%s()%> is missing its argument, use "
			"e.g. %<%s(x)%>", t->name.c_str (), t->name.c_str ());
	    else
	      error_at (loc, "type conversion takes one argument");
	    return error_value ();
	  }
	return lower_cast (fc, t, e->args[0], loc);
      }
  }
  if (callee->kind == E_IDENT && !fc.lookup_var (callee->name))
    {
      const std::string &n = callee->name;
      FnInfo *f = find_fn_named (fc, n);
      bool user_defined = f && f->mod && f->mod != comp.builtin;
      if (!user_defined)
	{
	  bool handled;
	  Value r = lower_builtin_fn (fc, e, n, &handled);
	  if (handled)
	    return r;
	}
      if (f)
	{
	  if (!e->targs.empty () && callee->targs.empty ())
	    callee->targs = e->targs;
	  return call_fn (fc, f, nullptr, e->args, loc, expected, e);
	}
      /* A global or constant of function type.  */
      Value v = lower_ident (fc, callee, nullptr);
      if (!v.ok ())
	return v;
      return call_fn_value (fc, v, e->args, loc);
    }
  if (callee->kind == E_SELECTOR)
    {
      Expr *a = callee->a;
      const std::string &mname = callee->name;
      if (a->kind == E_IDENT && !fc.lookup_var (a->name)
	  && !fc.ct.count (a->name))
	{
	  /* C.fn(...)  */
	  if (a->name == "C")
	    {
	      FnInfo *cf = find_c_fn (fc.mod, mname);
	      if (!cf)
		{
		  error_at (loc, "C function %qs is not declared; add "
				 "%<fn C.%s(...) type%>", mname.c_str (),
			    mname.c_str ());
		  return error_value ();
		}
	      return call_fn (fc, cf, nullptr, e->args, loc, expected, e);
	    }
	  /* mod.fn(...)  */
	  if (fc.file)
	    {
	      FileScope &fs = file_scope (fc.file);
	      auto it = fs.aliases.find (a->name);
	      if (it != fs.aliases.end ())
		{
		  Module *m = it->second;
		  auto ft = m->fns.find (mname);
		  if (ft != m->fns.end ())
		    {
		      if (!e->targs.empty ())
			callee->targs = e->targs;
		      Expr tmp = *callee;
		      return call_fn (fc, ft->second, nullptr, e->args, loc,
				      expected, e);
		    }
		  /* A const/global of function type.  */
		  Value v = lower_selector (fc, callee, nullptr);
		  if (!v.ok ())
		    return v;
		  return call_fn_value (fc, v, e->args, loc);
		}
	    }
	  /* Type.static_method(...) / Enum.from(...) / Type.method(recv)  */
	  VType *t = nullptr;
	  if (is_type_expr (fc, a, &t) && t)
	    {
	      /* As with the official compiler, an alias has the static
		 methods of the type that it names too, but not those of
		 one that that type names.  */
	      if (t->kind == TK_ALIAS && !t->elem)
		resolve_alias (t);
	      for (VType *st = t; st;
		   st = st == t && st->kind == TK_ALIAS ? st->elem : nullptr)
		{
		  auto sm = st->methods.find ("static:" + mname);
		  if (sm != st->methods.end ())
		    return call_fn (fc, sm->second, nullptr, e->args, loc,
				    expected, e);
		}
	      VType *u = unalias (t);
	      if (u->kind == TK_ENUM && (mname == "from" || mname == "zero"
					 || mname == "from_string"))
		{
		  bool handled;
		  std::vector<Expr *> args = e->args;
		  Value dummy (NULL_TREE, t);
		  Value r = builtin_method (fc, dummy, e, "static:" + mname,
					    args, expected, &handled);
		  if (handled)
		    return r;
		}
	      if (u->kind == TK_SUM)
		{
		  bool handled = false;
		  Value r = named_variant_call (fc, t, mname, e, loc, &handled);
		  if (handled)
		    return r;
		}
	      FnInfo *m = find_method (t, mname, nullptr);
	      if (m)
		return call_fn (fc, m, nullptr, e->args, loc, expected, e);
	      error_at (loc, "type %qs has no method %qs", t->name.c_str (),
			mname.c_str ());
	      return error_value ();
	    }
	}
      /* A value method call.  */
      /* `[1, 2, 3].to_fixed_size()` is the fixed array literal.  */
      if (a->kind == E_ARRAY_LIT && mname == "to_fixed_size"
	  && e->args.empty ())
	{
	  a->flag = true;
	  return lower_expr (fc, a, expected);
	}
      /* mod.Type.static_method(...), mod.Type.Variant(x) and
	 Type[T].Variant(x).  */
      if ((a->kind == E_SELECTOR && a->a && a->a->kind == E_IDENT
	   && !fc.lookup_var (a->a->name))
	  || (a->kind == E_IDENT && !a->targs.empty ())
	  || a->kind == E_TYPE)
	{
	  VType *t = nullptr;
	  if (is_type_expr (fc, a, &t) && t)
	    {
	      /* As with the official compiler, an alias has the static
		 methods of the type that it names too, but not those of
		 one that that type names.  */
	      if (t->kind == TK_ALIAS && !t->elem)
		resolve_alias (t);
	      for (VType *st = t; st;
		   st = st == t && st->kind == TK_ALIAS ? st->elem : nullptr)
		{
		  auto sm = st->methods.find ("static:" + mname);
		  if (sm != st->methods.end ())
		    return call_fn (fc, sm->second, nullptr, e->args, loc,
				    expected, e);
		}
	      /* mod.Enum.from(...), mod.Enum.zero() and
		 mod.Enum.from_string(...), as without the module.  */
	      if (unalias (t)->kind == TK_ENUM
		  && (mname == "from" || mname == "zero"
		      || mname == "from_string"))
		{
		  bool handled;
		  std::vector<Expr *> args = e->args;
		  Value dummy (NULL_TREE, t);
		  Value r = builtin_method (fc, dummy, e, "static:" + mname,
					    args, expected, &handled);
		  if (handled)
		    return r;
		}
	      if (unalias (t)->kind == TK_SUM)
		{
		  bool handled = false;
		  Value r = named_variant_call (fc, t, mname, e, loc,
						&handled);
		  if (handled)
		    return r;
		}
	    }
	}
      /* A method with a shared receiver, called on a shared variable,
	 takes its shared block, outside lock blocks too.  */
      if (a->kind == E_IDENT)
	if (LocalVar *slv = fc.lookup_var (a->name))
	  if (slv->is_shared)
	    if (FnInfo *sm = find_method (slv->type, mname, nullptr))
	      if ((resolve_fn (sm), sm->recv_shared))
		{
		  Value srecv (slv->decl, shared_of (slv->type));
		  return call_fn (fc, sm, &srecv, e->args, loc, expected, e);
		}
      /* As with the official compiler, the methods that read an array and
	 that it has no declaration of need no lock.  */
      static const char *const unlocked_methods[] = {
	"all", "any", "clone", "contains", "count", "filter", "first",
	"index", "last", "last_index", "map", "reverse", "sorted"
      };
      bool reads_unlocked = false;
      for (const char *um : unlocked_methods)
	if (mname == um && (mname != "sorted" || e->args.empty ()))
	  {
	    VType *at = expr_static_type (fc, a);
	    reads_unlocked = at && unalias (at)->kind == TK_ARRAY;
	  }
      /* Nor, for the official compiler, does sort() in unsafe code.  */
      if (flag_v_issue_compatible && fc.unsafe_depth > 0
	  && mname == "sort")
	reads_unlocked = true;
      /* Nor do those that lock a shared field by themselves.  */
      bool array_op = false, changes = false;
      if (!reads_unlocked && a->kind == E_SELECTOR
	  && self_locking_read (e, &array_op, &changes) && changes)
	{
	  tree blk;
	  std::string n;
	  bool arr = false;
	  fc.push_stmts ();
	  reads_unlocked = unlocked_shared_map (fc, a, &blk, &n, &arr) && arr;
	  fc.pop_stmts ();
	}
      if (!reads_unlocked
	  && refuse_unlocked_read (fc, a, "used as non-mut receiver"))
	return error_value ();
      bool saved_lfr = fc.lvalue_for_read;
      fc.lvalue_for_read = true;
      /* The official compiler changes the default value that a missing key
	 gives, and then drops it, but for delete() of a map.  */
      fc.receiver_changes = !(flag_v_issue_compatible && mname != "delete"
			      && strip_parens (a)->kind == E_INDEX)
			    && changes_receiver_p (expr_static_type (fc, a),
						   mname);
      /* `fixed[..2].sort()` sorts the elements of the fixed array.  */
      Value recv;
      {
	WholeValue whole (fc, mname == "str" ? a : nullptr);
	/* A cast, `Iface(x).read()` (see iface_refers).  */
	Expr *cast = strip_parens (a), *saved_read = iface_read_src;
	VType *ct = nullptr;
	if (cast->kind == E_CALL && cast->args.size () == 1 && cast->a
	    && is_type_name_expr (fc, cast->a, &ct) && ct
	    && unalias (ct)->kind == TK_IFACE)
	  {
	    FnInfo *m = find_method (ct, mname, nullptr);
	    if (m && m->decl && !m->decl->receiver.is_mut)
	      iface_read_src = strip_parens (cast->args[0]);
	  }
	recv = is_slice_expr (a) ? lower_slice_view (fc, a)
				 : lower_lvalue (fc, a);
	iface_read_src = saved_read;
      }
      fc.lvalue_for_read = saved_lfr;
      fc.receiver_changes = false;
      if (!recv.ok ())
	return recv;
      /* As V's documentation has it, what a reference parameter refers to
	 cannot be changed, a constant say, unless it is declared `mut`.  */
      if (recv.ref_param && !recv.is_mut && fc.unsafe_depth == 0
	  && !fc.discard && !translated_code (fc)
	  && unalias (recv.type)->kind == TK_PTR
	  && changes_receiver_p (recv.type, mname)
	  && unsafe_rule (fc, loc, Upstream::none, "%qs is an immutable "
			  "reference, declare it with %<mut%> to call %qs, "
			  "which changes what it refers to",
			  expr_to_string (a).c_str (), mname.c_str ()))
	return error_value ();
      /* The official builtin module's int_literal has its own hex and
	 hex_full, which show all 64 bits as i64's do, where int's show
	 the low 32.  */
      if (recv.type->kind == TK_INT_LIT
	  && (mname == "hex" || mname == "hex_full"))
	recv = Value (fold_convert (gcc_type (bt.i64), recv.t), bt.i64);
      else if (recv.type->kind == TK_INT_LIT || recv.type->kind == TK_FLOAT_LIT)
	recv = default_literal (recv);
      /* Builtin methods, but for a method that a module declares on an
	 array or a map type, its str() say, which comes first, as with
	 the official compiler.  */
      VType *ct = recv.type;
      while (ct && ct->kind == TK_PTR)
	ct = ct->elem;
      auto own = ct->methods.find (mname);
      bool own_method = (ct->kind == TK_ARRAY || ct->kind == TK_MAP
			 || ct->kind == TK_FIXED)
			&& own != ct->methods.end () && own->second->mod
			&& own->second->mod->name != "builtin";
      if (!own_method)
	{
	  bool handled = false;
	  std::vector<Expr *> args = e->args;
	  Value r = builtin_method (fc, recv, e, mname, args, expected,
				    &handled);
	  if (handled)
	    return r;
	}
      /* Through references to what has the method.  An alias of a
	 reference has methods of its own, as V's documentation has it, and,
	 as with the official compiler, not those of what it refers to, but
	 for the interfaces that it implements.  */
      auto alias_method = [&] (VType *t) -> bool {
	if (t->kind != TK_ALIAS)
	  return false;
	FnInfo *am = find_method (t, mname, nullptr);
	if (!am)
	  return false;
	for (VType *a = t; a && a->kind == TK_ALIAS; a = a->elem)
	  if (am->recv == a || (am->generic_of && am->generic_of->recv == a))
	    return true;
	return false;
      };
      VType *rt0 = recv.type;
      while (unalias (rt0)->kind == TK_PTR && !alias_method (rt0))
	{
	  if (rt0->kind == TK_ALIAS && mname != "str"
	      && !unalias (unalias (rt0)->elem)->is_c
	      && find_method (unalias (rt0)->elem, mname, nullptr))
	    {
	      error_at (loc, "type %qs has no method %qs, which the type "
			"that it refers to has", rt0->name.c_str (),
			mname.c_str ());
	      return error_value ();
	    }
	  rt0 = unalias (rt0)->elem;
	}
      /* In a branch of several variants of a sum, a method that each of
	 them has is that of the variant held, as with the official
	 compiler, rather than one of the sum.  */
      std::string vpath;
      const std::vector<int> *vset
	= unalias (rt0)->kind == TK_SUM && expr_path (callee->a, vpath)
	  ? fc.find_variant_set (vpath) : nullptr;
      if (vset && vset->size () > 1)
	{
	  VType *st = unalias (rt0);
	  const std::vector<VType *> &vs = sum_variants (st);
	  std::vector<FnInfo *> ms;
	  VType *ret = nullptr;
	  for (int i : *vset)
	    {
	      VType *vt = i >= 0 && (size_t) i < vs.size () ? vs[i] : nullptr;
	      FnInfo *vm = vt ? find_method (vt, mname, nullptr) : nullptr;
	      if (vm)
		resolve_fn (vm);
	      if (!vm || !vm->ret
		  || (ret && unalias (ret) != unalias (vm->ret)))
		{
		  ms.clear ();
		  break;
		}
	      ret = vm->ret;
	      ms.push_back (vm);
	    }
	  if (!ms.empty ())
	    {
	      Value sv = recv;
	      while (unalias (sv.type)->kind == TK_PTR)
		sv = deref (sv);
	      tree s = sv.lvalue ? sv.t : save_to_tmp (fc, sv.t);
	      bool has_ret = unalias (ret)->kind != TK_VOID;
	      tree res = has_ret ? fc.tmp (gcc_type (ret)) : NULL_TREE;
	      tree sw = build_panic ("the value is not one of the variants of "
				     "its match branch any more", loc);
	      for (size_t n = vset->size (); n-- > 0;)
		{
		  int i = (*vset)[n];
		  Value pv (v_sum_payload (s, st, i), vs[i]);
		  pv.lvalue = true;
		  pv.is_mut = sv.is_mut;
		  pv.sum_payload = sv.is_mut && sv.lvalue;
		  if (sv.lvalue)
		    pv.held_in = tree_cons (build_int_cst (unsigned_type_node,
							   i),
					    v_sum_tag (s), sv.held_in);
		  fc.push_stmts ();
		  Value c = call_fn (fc, ms[n], &pv, e->args, loc, expected, e);
		  if (c.ok () && c.t)
		    fc.add (has_ret ? build2 (MODIFY_EXPR, TREE_TYPE (res), res,
					      fold_convert (TREE_TYPE (res),
							    c.t))
			    : c.t);
		  tree body = fc.pop_stmts ();
		  if (!c.ok ())
		    return error_value ();
		  sw = build3 (COND_EXPR, void_type_node,
			       build2 (EQ_EXPR, boolean_type_node, v_sum_tag (s),
				       build_int_cst (unsigned_type_node, i)),
			       body, sw);
		}
	      fc.add (sw);
	      return has_ret ? Value (res, ret)
			     : Value (build_empty_stmt (loc), bt.void_);
	    }
	}
      std::vector<std::string> embeds;
      FnInfo *m = c_receiver_method (find_method (rt0, mname, nullptr,
						  &embeds),
				     unalias (recv.type)->kind == TK_PTR);
      /* As with the official compiler, x.str () is that of X, not of a struct
	 embedded in it.  */
      if (mname == "str" && e->args.empty () && !embeds.empty ())
	m = nullptr;
      /* As with the official compiler, a value narrowed to a variant of a
	 sum that has no such method has that of the sum, which takes the
	 sum.  Not so for interfaces, as V's documentation has it.  */
      std::string cpath;
      const SmartCast *sc = !m && expr_path (callee->a, cpath)
			    ? fc.find_cast (cpath) : nullptr;
      VType *dt = sc ? sc->from : nullptr;
      while (dt && unalias (dt)->kind == TK_PTR)
	dt = unalias (dt)->elem;
      if (FnInfo *sm = dt && unalias (dt)->kind == TK_SUM
		       ? find_method (dt, mname, nullptr) : nullptr)
	{
	  std::string saved_uncast = fc.uncast_path;
	  fc.uncast_path = cpath;
	  bool saved_read = fc.lvalue_for_read;
	  fc.lvalue_for_read = true;
	  fc.receiver_changes = sm->decl && sm->decl->receiver.is_mut;
	  Value whole = lower_lvalue (fc, callee->a);
	  fc.lvalue_for_read = saved_read;
	  fc.receiver_changes = false;
	  fc.uncast_path = saved_uncast;
	  if (!whole.ok ())
	    return whole;
	  return call_fn (fc, sm, &whole, e->args, loc, expected, e);
	}
      if (m && !(unalias (rt0)->kind == TK_IFACE && !m->decl->body
		 && m->recv == unalias (rt0)))
	{
	  if (!e->targs.empty ())
	    callee->targs = e->targs;
	  /* As with the official compiler, str() of a reference is `&nil`
	     when it is null, and of a reference to a value whose str()
	     takes a value, `&` and what that gives.  */
	  if (mname == "str" && e->args.empty () && m->decl
	      && m->decl->receiver.type
	      && unalias (recv.type)->kind == TK_PTR
	      && unalias (recv.type)->elem
	      && unalias (unalias (recv.type)->elem)->kind != TK_PTR)
	    {
	      bool by_value = m->decl->receiver.type->kind != TR_PTR
			      && !m->decl->receiver.is_mut;
	      Value rp (save_to_tmp (fc, recv.t), recv.type);
	      tree res = fc.tmp (gcc_string_type ());
	      fc.push_stmts ();
	      Value r = call_fn (fc, m, &rp, e->args, loc, expected, e);
	      if (r.ok () && by_value)
		r = Value (build_call_n (rt ("__v_string_concat"), 2,
					 build_v_string ("&"), r.t),
			   bt.string);
	      if (r.ok ())
		fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, r.t));
	      tree call = fc.pop_stmts ();
	      if (!r.ok ())
		return r;
	      fc.add (build3 (COND_EXPR, void_type_node,
			      build2 (EQ_EXPR, boolean_type_node, rp.t,
				      build_int_cst (TREE_TYPE (rp.t), 0)),
			      build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				      build_v_string ("&nil")),
			      call));
	      return Value (res, bt.string);
	    }
	  /* The official compiler has the str() of what a condition or a
	     cast takes out of an interface that was made of a reference
	     give that of the reference.  */
	  if (mname == "str" && e->args.empty () && recv.held_itab && m->decl)
	    {
	      tree itab = recv.held_itab;
	      Value r = call_fn (fc, m, &recv, e->args, loc, expected, e);
	      if (!r.ok () || unalias (r.type)->kind != TK_STRING)
		return r;
	      tree s = save_to_tmp (fc, r.t);
	      return Value (build3 (COND_EXPR, TREE_TYPE (s),
				    itab_of_ref (itab),
				    build_call_n (rt ("__v_string_concat"), 2,
						  build_v_string ("&"), s), s),
			    bt.string);
	    }
	  return call_fn (fc, m, &recv, e->args, loc, expected, e);
	}
      VType *u = unalias (rt0);
      if (u->kind == TK_IFACE)
	{
	  Value obj = recv;
	  while (unalias (obj.type)->kind == TK_PTR)
	    obj = deref (obj);
	  int idx = -1;
	  bool has_slot = iface_method_slot (u, mname, &idx) && idx >= 0;
	  /* A generic interface without its type arguments, of which the
	     official compiler calls the methods of each type that it holds
	     with its own types: the method of the instance for the types
	     that the arguments give, which what it holds must implement.  */
	  if (has_slot)
	    {
	      const IfaceMethod &gm = u->iface->methods[idx];
	      bool generic_sig = gm.ret && type_has_generic (gm.ret);
	      for (VType *pt0 : gm.params)
		generic_sig |= pt0 && type_has_generic (pt0);
	      if (generic_sig)
		{
		  std::map<std::string, VType *> inferred;
		  for (size_t i = 0; i < gm.params.size ()
				     && i < e->args.size (); i++)
		    if (type_has_generic (gm.params[i]))
		      if (VType *at = expr_type_quiet (fc, e->args[i]))
			unify (gm.params[i],
			       at->kind == TK_INT_LIT ? bt.int_
			       : at->kind == TK_FLOAT_LIT ? bt.f64 : at,
			       inferred);
		  if (expected && gm.ret)
		    unify (gm.ret, expected, inferred);
		  std::vector<VType *> targs;
		  for (auto &g : u->generic_params)
		    if (inferred.count (g) && !type_has_generic (inferred[g]))
		      targs.push_back (inferred[g]);
		  VType *inst = targs.size () == u->generic_params.size ()
				&& !targs.empty ()
				? instantiate_struct (u, targs, loc) : nullptr;
		  if (!inst || is_error (inst))
		    {
		      sorry_at (loc, "calling method %qs of generic interface "
				"%qs used without type arguments, which the "
				"arguments do not give", mname.c_str (),
				u->name.c_str ());
		      return error_value ();
		    }
		  bool is_mut = obj.is_mut, lv = obj.lvalue;
		  obj = Value (save_to_tmp (fc, recast_iface (fc, obj.t,
							      inst)), inst);
		  obj.lvalue = lv;
		  obj.is_mut = is_mut;
		  u = unalias (inst);
		  has_slot = iface_method_slot (u, mname, &idx) && idx >= 0;
		}
	    }
	  if (has_slot)
	    {
	      std::vector<Value> args;
	      const IfaceMethod &im = u->iface->methods[idx];
	      /* As V's documentation has it, a method that @[unsafe] marks is
		 called only in unsafe code, also through an interface, which
		 the official compiler warns about.  */
	      if (im.is_unsafe && !unsafe_calls_ok (fc))
		stricter_rule (loc, Upstream::warning,
			       "method %qs must be called from an %<unsafe%> "
			       "block", (u->name + "." + mname).c_str ());
	      /* As the official V compiler has it, but for an immutable
		 field of a mutable struct, and what a rlock block locks.  */
	      std::string locked;
	      if (im.is_mut && obj.lvalue && !obj.is_mut && obj.src)
		locked = read_locked_part (fc, obj.src);
	      if (!locked.empty ())
		{
		  if (stricter_rule (loc, Upstream::none, "%qs has an "
				     "%<rlock%> but needs a %<lock%>",
				     locked.c_str ()))
		    return error_value ();
		}
	      else if (im.is_mut && obj.lvalue && !obj.is_mut
		  && fc.unsafe_depth == 0 && !fc.discard
		  && unsafe_rule (fc, loc, obj.imm_field ? Upstream::none
				  : Upstream::error, "the receiver of %qs is "
				  "immutable, but the method needs a mutable "
				  "one", mname.c_str ()))
		return error_value ();
	      size_t np = im.params.size ();
	      size_t fixed = im.variadic && np ? np - 1 : np;
	      for (size_t i = 0; i < e->args.size (); i++)
		{
		  if (im.variadic && i >= fixed)
		    break;
		  VType *pt = i < im.params.size () ? im.params[i] : nullptr;
		  Value v;
		  if (i < im.param_mut.size () && im.param_mut[i]
		      && mut_opt_param_p (pt))
		    {
		      tree d = mut_option_arg (fc, e->args[i], pt, true);
		      if (!d)
			return error_value ();
		      v = Value (build_simple_mem_ref (d), pt);
		      v.mut_opt = d;
		    }
		  else if (i < im.param_mut.size () && im.param_mut[i])
		    {
		      v = lower_lvalue (fc, e->args[i]);
		      if (v.ok ())
			check_mut_arg (fc, e->args[i], v);
		    }
		  else
		    v = lower_expr (fc, e->args[i], pt);
		  if (!v.ok ())
		    return error_value ();
		  args.push_back (v);
		}
	      /* The variadic arguments, in an array, or an array decomposed
		 for them.  */
	      if (im.variadic && np && e->args.size () >= fixed)
		{
		  VType *at = im.params[np - 1];
		  VType *et = unalias (at)->elem;
		  if (e->args.size () == np && e->args[np - 1]->kind == E_SPREAD)
		    {
		      Value v = lower_expr (fc, e->args[np - 1]->a, at);
		      if (!v.ok ())
			return error_value ();
		      args.push_back (v);
		    }
		  else
		    {
		      std::vector<tree> elems;
		      for (size_t i = fixed; i < e->args.size (); i++)
			{
			  Value v = lower_expr (fc, e->args[i], et);
			  Value c = v.ok () ? convert_to (fc, v, et,
							  e->args[i]->loc,
							  "argument")
					    : v;
			  if (!c.ok ())
			    return error_value ();
			  elems.push_back (c.t);
			}
		      args.push_back (make_array_from (fc, at, elems));
		    }
		}
	      Value r = call_iface_method (fc, obj, mname, args, loc);
	      /* The official compiler has `(x as Iface).str()` of an X that a
		 condition narrows from an interface to a type give that of a
		 reference.  */
	      Expr *as = strip_parens (callee->a);
	      std::string apath;
	      const SmartCast *ac = as->kind == E_AS && as->a
				    && expr_path (strip_parens (as->a), apath)
				    ? fc.find_cast (apath) : nullptr;
	      if (flag_v_issue_compatible && mname == "str" && args.empty ()
		  && r.ok () && unalias (r.type)->kind == TK_STRING && ac
		  && ac->from && unalias (ac->from)->kind == TK_IFACE
		  && ac->to && unalias (ac->to)->kind != TK_IFACE)
		r = Value (build_call_n (rt ("__v_string_concat"), 2,
					 build_v_string ("&"), r.t), bt.string);
	      return r;
	    }
	  /* A method with a body of an embedded interface, which takes the
	     value as that interface.  */
	  VType *owner = nullptr;
	  if (FnInfo *em = embedded_iface_method (u, mname, &owner))
	    {
	      Value conv = convert_to (fc, obj, owner, loc);
	      if (!conv.ok ())
		return conv;
	      return call_fn (fc, em, &conv, e->args, loc, expected, e);
	    }
	}
      /* A field holding a function, or as with the official compiler, a
	 reference to one, or an option of one that a condition narrows to
	 the function.  */
      Value fv = field_access (fc, recv, mname, loc, true);
      if (fv.ok () && !union_read_ok (fc, fv, loc, Upstream::warning))
	return error_value ();
      while (fv.ok () && unalias (fv.type)->kind == TK_PTR
	     && unalias (fv.type)->elem
	     && (unalias (unalias (fv.type)->elem)->kind == TK_FN
		 || unalias (unalias (fv.type)->elem)->kind == TK_PTR))
	fv = deref (fv);
      std::string fpath;
      if (fv.ok () && unalias (fv.type)->kind == TK_OPTION
	  && unalias (fv.type)->elem
	  && unalias (unalias (fv.type)->elem)->kind == TK_FN
	  && expr_path (e->a, fpath) && fc.find_cast (fpath))
	fv = lower_expr (fc, e->a);
      if (fv.ok () && unalias (fv.type)->kind == TK_FN)
	return call_fn_value (fc, fv, e->args, loc);
      /* Generic str() for any type.  */
      if (mname == "str" && e->args.empty ())
	return to_string (fc, recv, loc);
      /* free() of a value of a type without a free() method of its own
	 does nothing, as with the official V compiler.  */
      if (mname == "free" && e->args.empty ())
	{
	  VType *ft = unalias (recv.type);
	  /* Generic functions name it only where the type has it.  */
	  if (ft->kind != TK_OPTION && ft->kind != TK_RESULT
	      && ft->kind != TK_VOID && ft->kind != TK_TUPLE
	      && fc.subst.empty ())
	    {
	      if (recv.t && TREE_SIDE_EFFECTS (recv.t) && !fc.discard)
		fc.add (recv.t);
	      return Value (build_empty_stmt (loc), bt.void_);
	    }
	}
      error_at (loc, "type %qs has no method %qs", recv.type->name.c_str (),
		mname.c_str ());
      return error_value ();
    }
  /* Calling an arbitrary function value.  */
  Value fv = lower_expr (fc, callee);
  if (!fv.ok ())
    return fv;
  return call_fn_value (fc, fv, e->args, loc,
			strip_parens (callee)->kind == E_FN_LIT);
}

/* ---------------------------------------------------------------------
   Builtin methods of arrays, maps, strings, channels, threads, enums and
   sum types.  */

/* Whether E names the identifier NAME anywhere.  */

static bool
mentions_ident (Expr *e, const char *name)
{
  if (!e)
    return false;
  if (e->kind == E_IDENT && e->name == name)
    return true;
  if (mentions_ident (e->a, name) || mentions_ident (e->b, name)
      || mentions_ident (e->c, name))
    return true;
  for (Expr *x : e->args)
    if (mentions_ident (x, name))
      return true;
  return false;
}

static Value
lower_with_it (FnCtx &fc, Expr *arg, Value elem, VType *expected,
	       const char *name = "it")
{
  /* A function literal in parentheses is that function literal, as with
     the official compiler.  */
  if (arg->kind == E_PAREN && arg->a && strip_parens (arg)->kind == E_FN_LIT)
    arg = strip_parens (arg);
  /* A selector that names a function, as `Type.from` or `mod.f`, without
     the element in it: a function to call with the element.  */
  bool fn_selector = false;
  if (arg->kind == E_SELECTOR && !mentions_ident (arg, name))
    {
      VType *at = expr_type_quiet (fc, arg);
      fn_selector = at && unalias (at)->kind == TK_FN;
    }
  /* A variable holding a function, as with the official compiler.  */
  bool fn_var = false;
  if (arg->kind == E_IDENT && arg->name != name)
    if (LocalVar *lv = fc.lookup_var (arg->name))
      fn_var = lv->type && unalias (lv->type)->kind == TK_FN;
  /* A function value or a lambda: call it with the element.  */
  if (arg->kind == E_FN_LIT || arg->kind == E_LAMBDA || fn_selector || fn_var
      || (arg->kind == E_IDENT && !fc.lookup_var (arg->name)
	  && find_fn_named (fc, arg->name)))
    {
      std::vector<VType *> ps (1, elem.type);
      std::vector<bool> muts (1, false);
      VType *ft = fn_type (ps, muts, expected ? expected : bt.void_, false,
			   false);
      Value fv;
      if (arg->kind == E_LAMBDA)
	{
	  if (!expected)
	    {
	      /* Infer the lambda's return type from its body.  */
	      fc.push_stmts ();
	      fc.push_scope ();
	      if (!arg->names.empty ())
		fc.declare (arg->names[0], elem.type, elem.t, false, arg->loc);
	      Value probe = lower_expr (fc, arg->a);
	      fc.pop_scope ();
	      fc.pop_stmts ();
	      ft = fn_type (ps, muts, probe.ok () ? default_literal (probe).type
						 : bt.void_, false, false);
	    }
	  fv = lower_lambda_as_fn (fc, arg, unalias (ft));
	}
      else
	fv = lower_expr (fc, arg, ft);
      if (!fv.ok ())
	return error_value ();
      VType *uf = unalias (fv.type);
      if (uf->kind != TK_FN || uf->params.size () != 1)
	{
	  error_at (arg->loc, "expected a function taking one argument");
	  return error_value ();
	}
      vec<tree, va_gc> *av = NULL;
      Value c = stored_value (fc, elem, uf->params[0], arg->loc,
			      "callback argument");
      if (!c.ok ())
	return error_value ();
      vec_safe_push (av, c.t);
      tree call = build_call_vec_v (save_to_tmp (fc, fv.t), av);
      return Value (call, uf->ret);
    }
  fc.push_scope ();
  /* As with the official compiler, `it` is the element itself where it
     has storage of the heap, so that `&it` is the element's address; an
     element of a fixed array, which may be on the stack, is copied, so
     that no reference to it outlives it.  */
  tree v;
  if (elem.lvalue && !TREE_SIDE_EFFECTS (elem.t)
      && TREE_CODE (elem.t) != ARRAY_REF)
    v = elem.t;
  else
    {
      v = fc.make_var (gcc_type (elem.type), name);
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (v), v, elem.t));
    }
  fc.declare (name, elem.type, v, false, arg->loc)->implicit = true;
  Value r = lower_expr (fc, arg, expected);
  fc.pop_scope ();
  return r;
}

/* The checks V makes on the arguments of `sort` and `sorted`.  A sort
   condition is one `<` or `>` comparison of two different operands, each
   an identifier, index, selector or call that names only `a` and `b`;
   like V, `sorted` takes any condition.  Without a condition, aggregate
   elements need a `<` operator.  Returns false after reporting.  */

static Expr *
sort_first_invalid_ident (FnCtx &fc, Expr *e)
{
  if (!e)
    return nullptr;
  if (e->kind == E_IDENT)
    return e->name == "a" || e->name == "b" ? nullptr : e;
  /* The type of a conversion names no variable.  */
  if (!cast_call_p (fc, e))
    if (Expr *r = sort_first_invalid_ident (fc, e->a))
      return r;
  if (Expr *r = sort_first_invalid_ident (fc, e->b))
    return r;
  if (Expr *r = sort_first_invalid_ident (fc, e->c))
    return r;
  for (Expr *x : e->args)
    if (Expr *r = sort_first_invalid_ident (fc, x))
      return r;
  return nullptr;
}

static bool
sort_operand_shape_ok (FnCtx &fc, Expr *e)
{
  while (e && e->kind == E_PAREN && e->a)
    e = e->a;
  if (!e)
    return false;
  if (e->kind == E_CALL)
    return !cast_call_p (fc, e);
  return e->kind == E_IDENT || e->kind == E_INDEX || e->kind == E_SELECTOR;
}

static bool
check_sort_args (FnCtx &fc, const std::string &name, VType *et,
		 std::vector<Expr *> &args, location_t loc)
{
  if (args.empty ())
    {
      VType *u = unalias (et);
      bool aggregate = u && (u->kind == TK_ARRAY || u->kind == TK_FIXED
			     || u->kind == TK_MAP || u->kind == TK_SUM
			     || u->kind == TK_IFACE
			     || u->kind == TK_STRUCT);
      if (aggregate && !find_method (et, "<", nullptr)
	  && !(et->kind == TK_ALIAS && find_method (u, "<", nullptr)))
	{
	  error_at (loc, "custom sorting condition must be supplied for "
		    "type %<%s%>", type_name (et).c_str ());
	  return false;
	}
      return true;
    }
  Expr *cond = args[0];
  if (cond->kind == E_LAMBDA)
    {
      if (cond->names.size () != 2)
	{
	  error_at (cond->loc, "%<.%s()%> lambda should have 2 parameters, "
		    "but got %d", name.c_str (), (int) cond->names.size ());
	  return false;
	}
      return true;
    }
  if (name != "sort")
    return true;
  bool ok = true;
  if (cond->kind != E_INFIX)
    {
      error_at (loc, "%<.sort()%> can only use %<<%> or %<>%> comparison");
      return false;
    }
  if (cond->op != T_LT && cond->op != T_GT)
    {
      error_at (loc, "%<.sort()%> can only use %<<%> or %<>%> comparison");
      ok = false;
    }
  if (expr_to_string (cond->a) == expr_to_string (cond->b))
    {
      error_at (loc, "%<.sort()%> cannot use same argument");
      ok = false;
    }
  if (Expr *bad = sort_first_invalid_ident (fc, cond))
    {
      error_at (bad->loc, "can not access external variable %<%s%>",
		bad->name.c_str ());
      if (!fc.lookup_var (bad->name))
	error_at (loc, "%<.sort()%> can only use %<a%> or %<b%> as "
		  "argument, e.g. %<arr.sort(a < b)%>");
      ok = false;
    }
  else if (!sort_operand_shape_ok (fc, cond->a)
	   || !sort_operand_shape_ok (fc, cond->b))
    {
      error_at (loc, "%<.sort()%> can only use %<a%> or %<b%> as "
		"argument, e.g. %<arr.sort(a < b)%>");
      error_at (loc, "%<.sort()%> can only use ident, index, selector or "
		"call as argument, e.g. %<arr.sort(a < b)%>, "
		"%<arr.sort(a.id < b.id)%>, %<arr.sort(a[0] < b[0])%>");
      ok = false;
    }
  return ok;
}

static tree
sort_compare_fn (FnCtx &fc, VType *et, Expr *cond, bool desc_default)
{
  /* A comparison function int (const void *, const void *) for qsort-like
     sorting.  The condition uses `a` and `b`; true means a before b.  */
  static int counter;
  tree egt = gcc_type (et);
  tree fntype = build_function_type_list (integer_type_node, ptr_type_node,
					  ptr_type_node, NULL_TREE);
  std::string name = "__v_sort_cmp_" + std::to_string (++counter);
  tree decl = new_function (name, fntype, false, false);
  Module *mod = fc.mod;
  FileUnit *file = fc.file;
  std::map<std::string, VType *> subst = fc.subst;
  queue_job ([=] () {
    FnCtx c;
    c.mod = mod;
    c.file = file;
    c.subst = subst;
    c.fndecl = decl;
    c.ret = bt.i32;
    current_function_decl = decl;
    allocate_struct_function (decl, false);
    c.push_scope ();
    c.push_stmts ();
    tree pa = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("pa"),
			  ptr_type_node);
    tree pb = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("pb"),
			  ptr_type_node);
    DECL_ARG_TYPE (pa) = ptr_type_node;
    DECL_ARG_TYPE (pb) = ptr_type_node;
    DECL_CONTEXT (pa) = decl;
    DECL_CONTEXT (pb) = decl;
    DECL_CHAIN (pa) = pb;
    DECL_ARGUMENTS (decl) = pa;
    tree pt = build_pointer_type (egt);
    Value a (build_simple_mem_ref (fold_convert (pt, pa)), et);
    a.lvalue = true;
    Value b (build_simple_mem_ref (fold_convert (pt, pb)), et);
    b.lvalue = true;
    tree before, after;
    if (cond)
      {
	tree va = c.make_var (pt, nullptr);
	tree vb = c.make_var (pt, nullptr);
	c.add (build2 (MODIFY_EXPR, pt, va, fold_convert (pt, pa)));
	c.add (build2 (MODIFY_EXPR, pt, vb, fold_convert (pt, pb)));
	c.push_scope ();
	LocalVar *la = c.declare ("a", et, va, false, UNKNOWN_LOCATION);
	la->is_ref = la->implicit = true;
	LocalVar *lb = c.declare ("b", et, vb, false, UNKNOWN_LOCATION);
	lb->is_ref = lb->implicit = true;
	Value v1 = lower_expr (c, cond, bt.bool_);
	v1 = convert_to (c, v1, bt.bool_, cond->loc);
	c.pop_scope ();
	/* Swapped.  */
	c.push_scope ();
	la = c.declare ("a", et, vb, false, UNKNOWN_LOCATION);
	la->is_ref = la->implicit = true;
	lb = c.declare ("b", et, va, false, UNKNOWN_LOCATION);
	lb->is_ref = lb->implicit = true;
	Value v2 = lower_expr (c, cond, bt.bool_);
	v2 = convert_to (c, v2, bt.bool_, cond->loc);
	c.pop_scope ();
	before = v1.ok () ? v1.t : boolean_false_node;
	after = v2.ok () ? v2.t : boolean_false_node;
      }
    else
      {
	Value lt = build_compare (c, T_LT, a, b, UNKNOWN_LOCATION);
	Value gt = build_compare (c, T_GT, a, b, UNKNOWN_LOCATION);
	before = lt.ok () ? lt.t : boolean_false_node;
	after = gt.ok () ? gt.t : boolean_false_node;
	if (is_float (et))
	  {
	    /* Like V, NaNs go last: x before y when x is a number and y is
	       NaN or larger.  */
	    tree x = save_expr (a.t), y = save_expr (b.t);
	    auto num = [] (tree v) {
	      return build2 (EQ_EXPR, boolean_type_node, v, v);
	    };
	    auto nan = [] (tree v) {
	      return build2 (NE_EXPR, boolean_type_node, v, v);
	    };
	    before = build2 (TRUTH_ANDIF_EXPR, boolean_type_node, num (x),
			     build2 (TRUTH_ORIF_EXPR, boolean_type_node, nan (y),
				     build2 (LT_EXPR, boolean_type_node, x,
					     y)));
	    after = build2 (TRUTH_ANDIF_EXPR, boolean_type_node, num (y),
			    build2 (TRUTH_ORIF_EXPR, boolean_type_node, nan (x),
				    build2 (LT_EXPR, boolean_type_node, y,
					    x)));
	  }
	if (desc_default)
	  std::swap (before, after);
      }
    tree res = DECL_RESULT (decl);
    /* 1 when the second element goes first, as the sort tests.  */
    tree r = build3 (COND_EXPR, integer_type_node, after, integer_one_node,
		     build3 (COND_EXPR, integer_type_node, before,
			     build_int_cst (integer_type_node, -1),
			     integer_zero_node));
    c.add (build1 (RETURN_EXPR, void_type_node,
		   build2 (MODIFY_EXPR, integer_type_node, res, r)));
    tree body = c.pop_stmts ();
    finish_function (decl, body, c.vars);
  });
  return build_fold_addr_expr (decl);
}

static Value
thread_wait (FnCtx &fc, tree handle, VType *rt_, location_t loc,
	     bool skip_empty = false)
{
  tree hdr = make_node (RECORD_TYPE);
  tree f_th = build_decl (UNKNOWN_LOCATION, FIELD_DECL,
			  get_identifier ("th"), ptr_type_node);
  DECL_CONTEXT (f_th) = hdr;
  tree fields = f_th;
  tree f_res = NULL_TREE;
  if (rt_->kind != TK_VOID)
    {
      f_res = build_decl (UNKNOWN_LOCATION, FIELD_DECL, get_identifier ("res"),
			  gcc_type (rt_));
      DECL_CONTEXT (f_res) = hdr;
      DECL_CHAIN (f_th) = f_res;
    }
  TYPE_FIELDS (hdr) = fields;
  layout_type (hdr);
  tree h = save_to_tmp (fc, fold_convert (build_pointer_type (hdr), handle));
  if (skip_empty)
    {
      /* As with the official compiler, an empty handle in an array of
	 threads gives the zero value.  */
      tree res = f_res ? fc.tmp (gcc_type (rt_)) : NULL_TREE;
      fc.push_stmts ();
      fc.add (build_call_n (rt ("__v_thread_join"), 1,
			    build3 (COMPONENT_REF, ptr_type_node,
				    build_simple_mem_ref (h), f_th,
				    NULL_TREE)));
      if (res)
	fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			build3 (COMPONENT_REF, TREE_TYPE (f_res),
				build_simple_mem_ref (h), f_res, NULL_TREE)));
      tree some = fc.pop_stmts ();
      std::string null_field;
      tree none = res && !flag_v_issue_compatible && fc.unsafe_depth == 0
		  && null_in_zero (rt_, &null_field, true)
		  ? build_panic ("wait() of a thread that was not started",
				 loc)
		  : res ? build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				  zero_val (rt_).t)
		  : build_empty_stmt (loc);
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (EQ_EXPR, boolean_type_node, h,
			      null_pointer_node),
		      none, some));
      return res ? Value (res, rt_) : Value (build_empty_stmt (loc), bt.void_);
    }
  /* As the official compiler, a handle of no thread is an error.  */
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (EQ_EXPR, boolean_type_node, h, null_pointer_node),
		  build_panic ("unable to join thread", loc),
		  build_empty_stmt (loc)));
  fc.add (build_call_n (rt ("__v_thread_join"), 1,
			build3 (COMPONENT_REF, ptr_type_node,
				build_simple_mem_ref (h), f_th, NULL_TREE)));
  if (!f_res)
    return Value (build_empty_stmt (loc), bt.void_);
  return Value (build3 (COMPONENT_REF, TREE_TYPE (f_res),
			build_simple_mem_ref (h), f_res, NULL_TREE), rt_);
}

static Value
enum_method (FnCtx &fc, Value recv, Expr *call, const std::string &name,
	     std::vector<Expr *> &args, bool *handled)
{
  VType *t = recv.type;
  VType *u = unalias (t);
  tree gt = gcc_type (u);
  *handled = true;
  if (name == "static:from" || name == "static:from_string")
    {
      /* Enum.from(int or string) returns a result, and, as with the
	 official compiler, Enum.from_string(string) an option.  */
      bool opt = name == "static:from_string";
      if (args.size () != 1)
	return error_value ();
      Value v = lower_expr (fc, args[0], opt ? bt.string : nullptr);
      if (opt && v.ok ())
	v = convert_to (fc, v, bt.string, args[0]->loc, "argument");
      if (!v.ok ())
	return v;
      VType *rt_ = opt ? option_of (t) : result_of (t);
      tree res = fc.tmp (gcc_type (rt_));
      resolve_enum (u);
      tree x = save_to_tmp (fc, default_literal (v).t);
      bool is_str = unalias (v.type)->kind == TK_STRING;
      Value fail;
      if (opt)
	fail = option_none (rt_);
      else
	{
	  before_vinit_check_call (fc, comp.builtin->fns["error"],
				   call->loc);
	  fail = result_error (fc, Value (build_call_n
					  (get_fn_decl (comp.builtin->fns
							["error"]), 1,
					   build_v_string ("invalid value")),
					  bt.ierror), rt_, call->loc);
	}
      tree chain = build2 (MODIFY_EXPR, TREE_TYPE (res), res, fail.t);
      for (size_t i = u->en->names.size (); i-- > 0;)
	{
	  tree cond;
	  if (is_str)
	    {
	      /* The official compiler takes `@type` only as that, which is
		 not what str() gives.  */
	      bool only = u->en->escaped[i] && flag_v_issue_compatible;
	      cond = build_call_n (rt ("__v_string_eq"), 2, x,
				   build_v_string ((only ? "@" : "")
						   + u->en->names[i]));
	      if (u->en->escaped[i] && !only)
		cond = build2 (TRUTH_ORIF_EXPR, boolean_type_node, cond,
			       build_call_n (rt ("__v_string_eq"), 2, x,
					     build_v_string
					       ("@" + u->en->names[i])));
	    }
	  else
	    cond = build2 (EQ_EXPR, boolean_type_node,
			   fold_convert (gcc_type (bt.i64), x),
			   build_int_cst (gcc_type (bt.i64),
					  u->en->values[i]));
	  Value okv = wrap_option (fc, Value (build_int_cst (gt,
							      u->en->values[i]),
					      t), rt_, call->loc);
	  chain = build3 (COND_EXPR, void_type_node, cond,
			  build2 (MODIFY_EXPR, TREE_TYPE (res), res, okv.t),
			  chain);
	}
      if (!is_str && u->en->is_flag)
	{
	  /* As with the official compiler, any combination of the flags,
	     none included.  */
	  unsigned HOST_WIDE_INT mask = 0;
	  for (auto val : u->en->values)
	    mask |= (unsigned HOST_WIDE_INT) val;
	  tree xi = fold_convert (gcc_type (bt.u64), x);
	  Value okv = wrap_option (fc, Value (fold_convert (gt, x), t), rt_,
				   call->loc);
	  chain = build3 (COND_EXPR, void_type_node,
			  build2 (EQ_EXPR, boolean_type_node,
				  build2 (BIT_AND_EXPR, gcc_type (bt.u64), xi,
					  build_int_cst (gcc_type (bt.u64),
							 ~mask)),
				  build_int_cst (gcc_type (bt.u64), 0)),
			  build2 (MODIFY_EXPR, TREE_TYPE (res), res, okv.t),
			  chain);
	}
      if (is_str && u->en->is_flag)
	{
	  /* The empty string is the zero flag value.  */
	  Value okv = wrap_option (fc, Value (build_int_cst (gt, 0), t), rt_,
				   call->loc);
	  chain = build3 (COND_EXPR, void_type_node,
			  build2 (EQ_EXPR, boolean_type_node,
				  str_field (x, "len"), isize_cst (0)),
			  build2 (MODIFY_EXPR, TREE_TYPE (res), res, okv.t),
			  chain);
	}
      fc.add (chain);
      return Value (res, rt_);
    }
  if (name == "static:zero")
    return Value (build_int_cst (gt, 0), t);
  if (!u->en->is_flag)
    {
      *handled = false;
      return error_value ();
    }
  auto arg_val = [&] () -> tree {
    if (args.empty ())
      return build_int_cst (gt, 0);
    Value v = lower_expr (fc, args[0], t);
    v = convert_to (fc, v, t, args[0]->loc);
    return v.ok () ? v.t : build_int_cst (gt, 0);
  };
  if (name == "has")
    return Value (build2 (NE_EXPR, boolean_type_node,
			  build2 (BIT_AND_EXPR, gt, recv.t, arg_val ()),
			  build_int_cst (gt, 0)), bt.bool_);
  if (name == "all")
    {
      tree m = save_to_tmp (fc, arg_val ());
      return Value (build2 (EQ_EXPR, boolean_type_node,
			    build2 (BIT_AND_EXPR, gt, recv.t, m), m), bt.bool_);
    }
  if (name == "is_empty")
    return Value (build2 (EQ_EXPR, boolean_type_node, recv.t,
			  build_int_cst (gt, 0)), bt.bool_);
  if (name == "set" || name == "clear" || name == "toggle"
      || name == "set_all" || name == "clear_all")
    {
      /* As V's documentation has it, they need a mutable receiver, but
	 in unsafe code, which may change any flag value that has storage;
	 the flags of an array are read-only outside unsafe code.  */
      if (!recv.lvalue)
	{
	  error_at (call->loc, "flag enum method %qs requires a mutable "
		    "receiver", name.c_str ());
	  return error_value ();
	}
      if (!recv.is_mut && fc.unsafe_depth == 0 && !fc.discard)
	{
	  if (!recv.array_field)
	    {
	      error_at (call->loc, "flag enum method %qs requires a mutable "
			"receiver", name.c_str ());
	      return error_value ();
	    }
	  if (unsafe_rule (fc, call->loc, Upstream::none, "%qs cannot be "
			   "modified outside %<unsafe%>: the fields of an "
			   "array are read-only",
			   expr_to_string (call->a->a).c_str ()))
	    return error_value ();
	}
      tree nv;
      if (name == "set")
	nv = build2 (BIT_IOR_EXPR, gt, recv.t, arg_val ());
      else if (name == "clear")
	nv = build2 (BIT_AND_EXPR, gt, recv.t,
		     build1 (BIT_NOT_EXPR, gt, arg_val ()));
      else if (name == "toggle")
	nv = build2 (BIT_XOR_EXPR, gt, recv.t, arg_val ());
      else if (name == "clear_all")
	nv = build_int_cst (gt, 0);
      else
	{
	  resolve_enum (u);
	  long long all = 0;
	  for (auto v : u->en->values)
	    all |= v;
	  nv = build_int_cst (gt, all);
	}
      return Value (build2 (MODIFY_EXPR, gt, recv.t, nv), bt.void_);
    }
  *handled = false;
  return error_value ();
}

/* Whether the array R, the receiver of CALL, may be sorted in place by
   the method NAME: if not, reports an error.  */

static bool
sorts_in_place_ok (FnCtx &fc, const Value &r, Expr *call,
		   const std::string &name)
{
  Expr *recv = call->a && call->a->kind == E_SELECTOR ? call->a->a : call->a;
  if (!r.lvalue)
    {
      error_at (call->loc, "%qs needs a mutable array", name.c_str ());
      return false;
    }
  if (fc.unsafe_depth > 0 || fc.discard)
    return true;
  if (!r.is_mut)
    {
      error_at (call->loc, "%qs is immutable, declare it with %<mut%>",
		expr_to_string (recv).c_str ());
      return false;
    }
  check_alias_elements (fc, recv);
  return true;
}

Value
builtin_method (FnCtx &fc, Value recv, Expr *call, const std::string &name,
		std::vector<Expr *> &args, VType *expected, bool *handled)
{
  *handled = true;
  location_t loc = call->loc;
  Value r = recv;
  if (name == "str" && args.empty () && recv.t)
    {
      VType *rt_ = unalias (recv.type);
      VType *pe = rt_->kind == TK_PTR && rt_->elem ? unalias (rt_->elem)
						   : nullptr;
      LocalVar *lv = v_printed_var (fc, recv);
      /* As with the official compiler, str() of a reference to an array, a
	 map or a sum is what printing that reference shows, `&nil` where it
	 is null.  */
      if (pe && (pe->kind == TK_ARRAY || pe->kind == TK_MAP
		 || pe->kind == TK_FIXED
		 || (pe->kind == TK_SUM
		     && !find_method (rt_->elem, "str", nullptr))))
	return to_string (fc, recv, loc);
      /* That of the variable of a loop over a reference to an array of
	 numbers has an `&` too, and, with the official compiler, that of a
	 `mut` parameter that is an array, which interpolation shows without
	 one.  */
      bool number = pe && lv && lv->elem_ref
		    && (is_numeric (pe) || pe->kind == TK_BOOL);
      if (number
	  || (flag_v_issue_compatible && recv.mut_ref && lv && lv->is_param
	      && (rt_->kind == TK_ARRAY || rt_->kind == TK_FIXED)))
	{
	  Value s = to_string (fc, recv, loc);
	  if (s.ok ())
	    s.t = build_call_n (rt ("__v_string_concat"), 2,
				build_v_string ("&"), s.t);
	  return s;
	}
    }
  /* Auto deref.  */
  if (r.t)
    while (unalias (r.type)->kind == TK_PTR)
      {
	VType *pe = unalias (unalias (r.type)->elem);
	if (pe->kind == TK_ARRAY || pe->kind == TK_MAP || pe->kind == TK_FIXED
	    || pe->kind == TK_STRING || pe->kind == TK_CHAN
	    || pe->kind == TK_SUM || pe->kind == TK_ENUM
	    || pe->kind == TK_THREAD)
	  r = deref (r);
	else
	  break;
      }
  VType *t = unalias (r.type);
  /* User methods on aliases take precedence.  */
  if (r.type->kind == TK_ALIAS && r.type->methods.count (name))
    {
      *handled = false;
      return error_value ();
    }
  if (t->kind == TK_ENUM)
    {
      Value v = enum_method (fc, r, call, name, args, handled);
      if (*handled)
	return v;
      *handled = true;
      if (name == "str" && args.empty () && !find_method (r.type, "str",
							    nullptr))
	return to_string (fc, r, loc);
      *handled = false;
      return error_value ();
    }
  /* The index of the type held, as typeof(T).idx has it, 0 for an
     interface value that holds nothing.  */
  if (name == "type_idx" && args.empty ()
      && (t->kind == TK_SUM || t->kind == TK_IFACE))
    {
      tree s = save_to_tmp (fc, r.t);
      if (t->kind == TK_IFACE)
	{
	  v_mark_addressable (s);
	  return Value (build_call_n (rt ("__v_iface_type_idx"), 1,
				      build_fold_addr_expr (s)), bt.int_);
	}
      const std::vector<VType *> &vs = sum_variants (t);
      tree res = isize_cst (0);
      for (size_t i = vs.size (); i-- > 0;)
	res = fold_build3 (COND_EXPR, v_int_type (),
			   build2 (EQ_EXPR, boolean_type_node,
				   component (s, "_typ"),
				   build_int_cst (unsigned_type_node, i)),
			   vs[i] ? type_index_cst (vs[i]) : isize_cst (0), res);
      return Value (res, bt.int_);
    }
  if (name == "type_name" && args.empty ()
      && (t->kind == TK_SUM || t->kind == TK_IFACE))
    {
      if (t->kind == TK_SUM)
	{
	  tree s = save_to_tmp (fc, r.t);
	  const std::vector<VType *> &vs = sum_variants (t);
	  tree res = fc.tmp (gcc_string_type ());
	  tree chain = build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			       build_v_string (""));
	  for (size_t i = vs.size (); i-- > 0;)
	    {
	      std::string n = i < sum_variant_names (t).size ()
			      && !sum_variant_names (t)[i].empty ()
			      && sum_variant_names (t)[i] != (vs[i] ? vs[i]->name : "")
			      ? variant_type_name (t, sum_variant_names (t)[i])
			      : (vs[i] ? vs[i]->name : "void");
	      /* The official compiler gives what follows the last dot.  */
	      if (flag_v_issue_compatible
		  && n.rfind ('.') != std::string::npos)
		n = n.substr (n.rfind ('.') + 1);
	      chain = build3 (COND_EXPR, void_type_node,
			      build2 (EQ_EXPR, boolean_type_node,
				      component (s, "_typ"),
				      build_int_cst (unsigned_type_node, i)),
			      build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				      build_v_string (n)), chain);
	    }
	  fc.add (chain);
	  return Value (res, bt.string);
	}
      tree o = save_to_tmp (fc, r.t);
      tree itab = fold_convert (build_pointer_type (ptr_type_node),
				component (o, "_itab"));
      tree ti = fold_convert (build_pointer_type (gcc_string_type ()),
			      build_simple_mem_ref (itab));
      /* Without the modules, as the official compiler has it.  */
      if (flag_v_issue_compatible)
	return Value (build_call_n (rt ("__v_unqualified"), 1,
				    build_simple_mem_ref (ti)), bt.string);
      return Value (build_simple_mem_ref (ti), bt.string);
    }
  if (t->kind == TK_THREAD && name == "wait" && args.empty ())
    return thread_wait (fc, r.t, t->elem, loc);
  if (t->kind == TK_CHAN)
    {
      if (name == "close" && args.empty ())
	return Value (build_call_n (rt ("__v_chan_close"), 1, r.t), bt.void_);
      /* close(err): receives that fail get `err`, as V's documentation
	 has it.  */
      if (name == "close" && args.size () == 1)
	{
	  Value ev = lower_expr (fc, args[0], bt.ierror);
	  ev = convert_to (fc, ev, bt.ierror, args[0]->loc);
	  if (!ev.ok ())
	    return error_value ();
	  tree et = fc.tmp_for (bt.ierror);
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (et), et, ev.t));
	  v_mark_addressable (et);
	  return Value (build_call_n (rt ("__v_chan_close_err"), 3, r.t,
				      build_fold_addr_expr (et),
				      fold_convert (v_int_type (),
						    TYPE_SIZE_UNIT
						    (TREE_TYPE (et)))),
			bt.void_);
	}
      if ((name == "try_push" || name == "try_pop") && args.size () == 1)
	{
	  VType *et = t->elem;
	  tree p;
	  if (name == "try_push")
	    {
	      Value v = lower_expr (fc, args[0], et);
	      v = stored_value (fc, v, et, loc);
	      if (!v.ok ())
		return error_value ();
	      p = build_fold_addr_expr (addressable_tmp (fc, v.t));
	    }
	  else
	    {
	      /* The storage of an element, or a reference to it, which the
		 element is written through, as V's documentation has it.  */
	      Value v = lower_lvalue (fc, args[0]);
	      if (!v.ok ())
		return error_value ();
	      VType *vu = unalias (v.type);
	      if (vu != unalias (et) && vu->kind == TK_PTR
		  && unalias (vu->elem) == unalias (et))
		p = v.t;
	      else if (vu != unalias (et))
		{
		  error_at (args[0]->loc, "cannot use %qs as %qs in argument",
			    v.type->name.c_str (), et->name.c_str ());
		  return error_value ();
		}
	      else if (!v.lvalue)
		{
		  error_at (args[0]->loc, "%<mut%> arguments must be variables");
		  return error_value ();
		}
	      else
		{
		  if (!v.is_mut)
		    error_at (args[0]->loc, "%qs is immutable, it cannot be "
			      "passed as a %<mut%> argument",
			      expr_to_string (args[0]).c_str ());
		  p = addr_of (fc, v);
		}
	    }
	  /* ChanState enum from builtin.  */
	  VType *cs = comp.builtin && comp.builtin->types.count ("ChanState")
		      ? comp.builtin->types["ChanState"] : bt.int_;
	  tree call_t = build_call_n (rt (name == "try_push"
					  ? "__v_chan_try_push"
					  : "__v_chan_try_pop"), 2, r.t, p);
	  return Value (fold_convert (gcc_type (cs), call_t), cs);
	}
    }
  if (t->kind == TK_MAP)
    {
      tree m = r.t;
      if (name == "keys" && args.empty ())
	return Value (build_call_n (rt ("__v_map_keys"), 1, m),
		      array_of (t->elem));
      if (name == "values" && args.empty ())
	return Value (build_call_n (rt ("__v_map_values"), 1, m),
		      array_of (t->elem2));
      if (name == "len" && args.empty ())
	return Value (build_call_n (rt ("__v_map_len"), 1, m), bt.int_);
      if (name == "clone" && args.empty ())
	return Value (build_call_n (rt ("__v_map_clone"), 1, m), r.type);
      /* free, unsafe in the official builtin module: releases the
	 storage of the map, which becomes empty.  */
      if (name == "free" && args.empty () && r.lvalue)
	{
	  if (!unsafe_calls_ok (fc))
	    stricter_rule (loc, Upstream::warning, "method %<map.free%> must "
			   "be called from an %<unsafe%> block");
	  return Value (build_call_n (rt ("__v_map_free"), 1,
				      fold_convert (build_pointer_type
						    (ptr_type_node),
						    addr_of (fc, r))),
			bt.void_);
	}
      if ((name == "move" || name == "delete" || name == "clear")
	  && !r.is_mut && fc.unsafe_depth == 0 && !fc.discard)
	{
	  error_at (loc, "%qs is immutable, declare it with %<mut%>",
		    expr_to_string (call->a && call->a->kind == E_SELECTOR
				    ? call->a->a : call->a).c_str ());
	  return error_value ();
	}
      if (name == "move" && args.empty ())
	return Value (m, r.type);
      if (name == "delete" && args.size () == 1)
	{
	  Value k = lower_expr (fc, args[0], t->elem);
	  k = convert_to (fc, k, t->elem, args[0]->loc);
	  if (!k.ok ())
	    return error_value ();
	  return Value (build_call_n (rt ("__v_map_delete"), 2, m,
				      map_key_ptr (fc, k, t->elem)), bt.void_);
	}
      if (name == "clear" && args.empty ())
	return Value (build_call_n (rt ("__v_map_clear"), 1, m), bt.void_);
      /* reserve(n), try_put(k, v): as the official builtin module's.  */
      if ((name == "reserve" && args.size () == 1)
	  || (name == "try_put" && args.size () == 2))
	{
	  if (!r.lvalue || (!r.is_mut && fc.unsafe_depth == 0))
	    {
	      error_at (loc, "%qs needs a mutable map", name.c_str ());
	      return error_value ();
	    }
	  tree mp = fold_convert (build_pointer_type (ptr_type_node),
				  addr_of (fc, r));
	  tree ks = elem_size_tree (t->elem), vs = elem_size_tree (t->elem2);
	  tree is_str = build_int_cst (integer_type_node,
				       unalias (t->elem)->kind == TK_STRING);
	  if (name == "reserve")
	    {
	      Value n = convert_to (fc, lower_expr (fc, args[0], bt.int_),
				    bt.int_, loc);
	      if (!n.ok ())
		return error_value ();
	      return Value (build_call_n (rt ("__v_map_reserve"), 5, mp, n.t,
					  ks, vs, is_str), bt.void_);
	    }
	  Value k = convert_to (fc, lower_expr (fc, args[0], t->elem), t->elem,
				args[0]->loc);
	  Value v = convert_to (fc, lower_expr (fc, args[1], t->elem2),
				t->elem2, args[1]->loc);
	  if (!k.ok () || !v.ok ())
	    return error_value ();
	  tree vp = build_fold_addr_expr (addressable_tmp (fc, v.t));
	  tree c = build_call_n (rt ("__v_map_try_put"), 6, mp,
				 map_key_ptr (fc, k, t->elem), vp, ks, vs,
				 is_str);
	  return Value (fold_convert (gcc_type (bt.bool_), c), bt.bool_);
	}
      if (name == "str" && args.empty ())
	return to_string (fc, r, loc);
      *handled = false;
      return error_value ();
    }
  /* A fixed array of threads waits for them as an array of them does,
     as with the official compiler.  */
  if (t->kind == TK_FIXED && t->elem && unalias (t->elem)->kind == TK_THREAD
      && name == "wait" && args.empty ())
    {
      tree addr = r.lvalue ? addr_of (fc, r)
		  : build_fold_addr_expr (save_to_tmp (fc, r.t));
      if (!r.lvalue)
	v_mark_addressable (TREE_OPERAND (addr, 0));
      r = Value (build_call_n (rt ("__v_array_from"), 4, isize_cst (t->len),
			       elem_size_tree (t->elem),
			       fold_convert (ptr_type_node, addr),
			       build_int_cst (integer_type_node, 0)),
		 array_of (t->elem));
      t = unalias (r.type);
    }
  if (t->kind == TK_ARRAY && unalias (t->elem)->kind == TK_THREAD
      && name == "wait" && args.empty ())
    {
      VType *rt_ = unalias (t->elem)->elem;
      /* Threads returning ?T or !T: the wait returns ?[]T or ![]T, which
	 fails with the first failure.  */
      VType *ur = unalias (rt_);
      if (ur->kind == TK_OPTION || ur->kind == TK_RESULT)
	{
	  VType *payload = ur->elem;
	  bool has_payload = unalias (payload)->kind != TK_VOID;
	  VType *arr_t = array_of (has_payload ? payload : bt.int_);
	  VType *out_t = ur->kind == TK_OPTION
			 ? option_of (has_payload ? arr_t : bt.void_)
			 : result_of (has_payload ? arr_t : bt.void_);
	  Value a = stable_array (fc, r);
	  tree res = fc.tmp (gcc_array_type ());
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			  build_call_n (rt ("__v_array_new"), 4, isize_cst (0),
					arr_field (a.t, "len"),
					elem_size_tree (has_payload ? payload
							: bt.int_),
					build_int_cst (integer_type_node, 0))));
	  tree failed = fc.tmp (boolean_type_node);
	  fc.add (build2 (MODIFY_EXPR, boolean_type_node, failed,
			  boolean_false_node));
	  tree first = fc.tmp (gcc_type (rt_));
	  for_each (fc, a, loc, [&] (Value el, tree, tree) {
	    Value w = thread_wait (fc, el.t, rt_, loc);
	    tree wt = save_to_tmp (fc, w.t);
	    fc.push_stmts ();
	    fc.add (build3 (COND_EXPR, void_type_node, failed,
			    build_empty_stmt (loc),
			    build2 (COMPOUND_EXPR, void_type_node,
				    build2 (MODIFY_EXPR, boolean_type_node,
					    failed, boolean_true_node),
				    build2 (MODIFY_EXPR, TREE_TYPE (first),
					    first, wt))));
	    tree bad = fc.pop_stmts ();
	    fc.push_stmts ();
	    if (has_payload)
	      {
		Value rv (res, arr_t);
		rv.lvalue = true;
		rv.is_mut = true;
		Value d (opt_data (wt), payload);
		Value p = array_push (fc, rv, d, loc, false);
		if (p.t)
		  fc.add (p.t);
	      }
	    tree good = fc.pop_stmts ();
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (NE_EXPR, boolean_type_node, opt_state (wt),
				    build_int_cst (TREE_TYPE (opt_state (wt)),
						   0)),
			    bad, good));
	  });
	  tree out = fc.tmp (gcc_type (out_t));
	  Value ok = wrap_option (fc, has_payload ? Value (res, arr_t)
				      : Value (NULL_TREE, bt.void_),
				  out_t, loc);
	  Value fail = ur->kind == TK_OPTION
		       ? option_none (out_t)
		       : result_error (fc, Value (res_err (first), bt.ierror),
				       out_t, loc);
	  fc.add (build3 (COND_EXPR, void_type_node, failed,
			  build2 (MODIFY_EXPR, TREE_TYPE (out), out, fail.t),
			  build2 (MODIFY_EXPR, TREE_TYPE (out), out, ok.t)));
	  return Value (out, out_t);
	}
      Value a = stable_array (fc, r);
      tree res = NULL_TREE;
      if (rt_->kind != TK_VOID)
	{
	  res = fc.tmp (gcc_array_type ());
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			  build_call_n (rt ("__v_array_new"), 4, isize_cst (0),
					arr_field (a.t, "len"),
					elem_size_tree (rt_),
					build_int_cst (integer_type_node, 0))));
	}
      for_each (fc, a, loc, [&] (Value el, tree, tree) {
	Value w = thread_wait (fc, el.t, rt_, loc, true);
	if (res)
	  {
	    Value rv (res, array_of (rt_));
	    rv.lvalue = true;
	    rv.is_mut = true;
	    Value p = array_push (fc, rv, w, loc, false);
	    if (p.t)
	      fc.add (p.t);
	  }
	else if (w.t)
	  fc.add (w.t);
      });
      if (res)
	return Value (res, array_of (rt_));
      return Value (build_empty_stmt (loc), bt.void_);
    }
  if (t->kind == TK_ARRAY || t->kind == TK_FIXED)
    {
      VType *et = t->elem;
      bool is_fixed = t->kind == TK_FIXED;
      VType *dyn = is_fixed ? array_of (et) : r.type;
      /* Methods needing a dynamic array view of a fixed array.  */
      auto as_dynamic = [&] () -> Value {
	if (!is_fixed)
	  return r;
	tree addr = addr_of (fc, r);
	return Value (build_call_n (rt ("__v_array_from"), 4,
				    isize_cst (t->len), elem_size_tree (et),
				    fold_convert (ptr_type_node, addr),
				    build_int_cst (integer_type_node, 0)),
		      dyn);
      };
      if (name == "filter" && args.size () == 1)
	{
	  Value a = stable_array (fc, r);
	  tree res = fc.tmp (gcc_array_type ());
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			  build_call_n (rt ("__v_array_new"), 4,
					isize_cst (0), isize_cst (0),
					elem_size_tree (et),
					build_int_cst (integer_type_node,
						       !type_contains_pointers
							 (et)))));
	  v_mark_addressable (res);
	  for_each (fc, a, loc, [&] (Value el, tree, tree) {
	    Value c = lower_with_it (fc, args[0], el, bt.bool_);
	    c = convert_to (fc, c, bt.bool_, loc);
	    if (!c.ok ())
	      return;
	    tree push = build_call_n (rt ("__v_array_push"), 3,
				      build_fold_addr_expr (res),
				      addr_of (fc, el), elem_size_tree (et));
	    fc.add (build3 (COND_EXPR, void_type_node, c.t, push,
			    build_empty_stmt (loc)));
	  });
	  return Value (res, dyn);
	}
      if (name == "map" && args.size () == 1)
	{
	  Value a = stable_array (fc, r);
	  /* Determine the result element type from the mapper.  */
	  VType *rt_ = nullptr;
	  if (expected && (unalias (expected)->kind
			   == (is_fixed ? TK_FIXED : TK_ARRAY)))
	    rt_ = unalias (expected)->elem;
	  if (!rt_)
	    {
	      fc.push_stmts ();
	      Value z = zero_val (et);
	      Value probe = lower_with_it (fc, args[0], Value (z.t, et),
					   nullptr);
	      fc.pop_stmts ();
	      if (!probe.ok ())
		return error_value ();
	      rt_ = default_literal (probe).type;
	    }
	  if (rt_->kind == TK_VOID)
	    {
	      error_at (loc, "the %<map%> function must return a value");
	      return error_value ();
	    }
	  /* As V's documentation has it, mapping a fixed array keeps its
	     length: a fixed array of what the mapper gives.  */
	  if (is_fixed)
	    {
	      VType *ft = fixed_of (rt_, t->len);
	      tree res = fc.tmp_for (ft);
	      for_each (fc, a, loc, [&] (Value el, tree idx, tree) {
		Value m = lower_with_it (fc, args[0], el, rt_);
		m = convert_to (fc, m, rt_, loc);
		if (!m.ok ())
		  return;
		tree slot = build4 (ARRAY_REF, gcc_type (rt_), res, idx,
				    NULL_TREE, NULL_TREE);
		fc.add (build2 (MODIFY_EXPR, TREE_TYPE (slot), slot, m.t));
	      });
	      return Value (res, ft);
	    }
	  tree res = fc.tmp (gcc_array_type ());
	  tree len = is_fixed ? isize_cst (t->len) : arr_field (a.t, "len");
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			  build_call_n (rt ("__v_array_new"), 4, isize_cst (0),
					len, elem_size_tree (rt_),
					build_int_cst (integer_type_node,
						       !type_contains_pointers
							 (rt_)))));
	  v_mark_addressable (res);
	  for_each (fc, a, loc, [&] (Value el, tree, tree) {
	    Value m = lower_with_it (fc, args[0], el, rt_);
	    m = convert_to (fc, m, rt_, loc);
	    if (!m.ok ())
	      return;
	    tree tmp = addressable_tmp (fc, m.t);
	    fc.add (build_call_n (rt ("__v_array_push"), 3,
				  build_fold_addr_expr (res),
				  build_fold_addr_expr (tmp),
				  elem_size_tree (rt_)));
	  });
	  return Value (res, array_of (rt_));
	}
      if ((name == "any" || name == "all") && args.size () == 1)
	{
	  bool is_any = name == "any";
	  Value a = stable_array (fc, r);
	  tree res = fc.tmp (boolean_type_node);
	  fc.add (build2 (MODIFY_EXPR, boolean_type_node, res,
			  build_bool (!is_any)));
	  /* As with the official compiler, the condition is tested for
	     every element, also after one decides the result.  */
	  for_each (fc, a, loc, [&] (Value el, tree, tree) {
	    Value c = lower_with_it (fc, args[0], el, bt.bool_);
	    c = convert_to (fc, c, bt.bool_, loc);
	    if (!c.ok ())
	      return;
	    tree cond = is_any ? c.t : build1 (TRUTH_NOT_EXPR,
					       boolean_type_node, c.t);
	    fc.add (build3 (COND_EXPR, void_type_node, cond,
			    build2 (MODIFY_EXPR, boolean_type_node, res,
				    build_bool (is_any)),
			    build_empty_stmt (loc)));
	  });
	  return Value (res, bt.bool_);
	}
      if (name == "count" && args.size () == 1)
	{
	  Value a = stable_array (fc, r);
	  tree res = fc.tmp (v_int_type ());
	  fc.add (build2 (MODIFY_EXPR, v_int_type (), res, isize_cst (0)));
	  for_each (fc, a, loc, [&] (Value el, tree, tree) {
	    Value c = lower_with_it (fc, args[0], el, bt.bool_);
	    /* As with the official compiler, an operation that gives an
	       integer, `it % 2`, counts the elements for which it is not
	       zero.  */
	    Expr *px = strip_parens (args[0]);
	    if (c.ok () && px->kind == E_INFIX && is_integer (unalias (c.type)))
	      c = Value (build2 (NE_EXPR, boolean_type_node, c.t,
				 build_zero_cst (TREE_TYPE (c.t))), bt.bool_);
	    c = convert_to (fc, c, bt.bool_, loc);
	    if (!c.ok ())
	      return;
	    fc.add (build3 (COND_EXPR, void_type_node, c.t,
			    build2 (MODIFY_EXPR, v_int_type (), res,
				    build2 (PLUS_EXPR, v_int_type (), res,
					    isize_cst (1))),
			    build_empty_stmt (loc)));
	  });
	  return Value (res, bt.int_);
	}
      if ((name == "contains" || name == "index" || name == "last_index")
	  && args.size () == 1)
	{
	  /* The array first, as with the official compiler.  */
	  if (TREE_SIDE_EFFECTS (r.t))
	    r = stable_array (fc, r);
	  Value x = lower_expr (fc, args[0], et);
	  x = searched_value (fc, x, et, args[0]->loc);
	  if (!x.ok ())
	    return error_value ();
	  if (name == "contains")
	    return array_contains (fc, r, x, loc);
	  Value a = stable_array (fc, r);
	  tree res = fc.tmp (v_int_type ());
	  fc.add (build2 (MODIFY_EXPR, v_int_type (), res, isize_cst (-1)));
	  Value xv (save_to_tmp (fc, x.t), x.type);
	  bool last = name == "last_index";
	  for_each (fc, a, loc, [&] (Value el, tree idx, tree brk) {
	    Value eq = build_eq (fc, el, xv, loc, false);
	    if (!eq.ok ())
	      return;
	    tree hit = alloc_stmt_list ();
	    append_to_statement_list_force
	      (build2 (MODIFY_EXPR, v_int_type (), res, idx), &hit);
	    if (!last)
	      append_to_statement_list_force
		(build1 (GOTO_EXPR, void_type_node, brk), &hit);
	    fc.add (build3 (COND_EXPR, void_type_node, eq.t, hit,
			    build_empty_stmt (loc)));
	  });
	  return Value (res, bt.int_);
	}
      /* As with the official compiler, a.equals(b) is a == b, though not
	 for arrays under an alias.  */
      if (name == "equals" && args.size () == 1 && !is_fixed
	  && recv.type->kind == TK_ARRAY)
	{
	  Value a = r.lvalue ? r : Value (save_to_tmp (fc, r.t), r.type);
	  Value b = lower_expr (fc, args[0], recv.type);
	  b = convert_to (fc, b, recv.type, args[0]->loc, "argument");
	  if (!b.ok ())
	    return error_value ();
	  return build_eq (fc, a, b, loc, false);
	}
      /* As with the official compiler, a.get(i) is the element i, or none
	 where there is none, as an option of the element, or the element
	 itself where it is an option; it is a private method of builtin,
	 which only tests may call.  */
      if (name == "get" && args.size () == 1 && !is_fixed)
	{
	  if (!flag_v_test)
	    {
	      error_at (loc, "method %<%s.get%> is private",
			recv.type->name.c_str ());
	      return error_value ();
	    }
	  Value a = stable_array (fc, r);
	  Value i = lower_expr (fc, args[0], bt.int_);
	  i = convert_to (fc, i, bt.int_, args[0]->loc, "argument");
	  if (!i.ok ())
	    return error_value ();
	  tree idx = save_to_tmp (fc, fold_convert (v_int_type (), i.t));
	  VType *ot = unalias (et)->kind == TK_OPTION ? et : option_of (et);
	  tree res = fc.tmp (gcc_type (ot));
	  fc.push_stmts ();
	  Value el = index_array (fc, a, Value (idx, bt.int_), loc, false);
	  Value some = convert_to (fc, el, ot, loc);
	  if (!some.ok ())
	    {
	      fc.pop_stmts ();
	      return error_value ();
	    }
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, some.t));
	  tree then_t = fc.pop_stmts ();
	  fc.push_stmts ();
	  Value none = convert_to (fc, Value (null_pointer_node, bt.none), ot,
				   loc);
	  if (!none.ok ())
	    {
	      fc.pop_stmts ();
	      return error_value ();
	    }
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, none.t));
	  tree else_t = fc.pop_stmts ();
	  tree in = build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
			    build2 (GE_EXPR, boolean_type_node, idx,
				    isize_cst (0)),
			    build2 (LT_EXPR, boolean_type_node, idx,
				    arr_field (a.t, "len")));
	  fc.add (build3 (COND_EXPR, void_type_node, in, then_t, else_t));
	  return Value (res, ot);
	}
      if ((name == "first" || name == "last") && args.empty ())
	{
	  Value a = stable_array (fc, r);
	  if (is_fixed)
	    {
	      long long i = name == "first" ? 0 : t->len - 1;
	      Value v (build4 (ARRAY_REF, gcc_type (et), a.t, size_int (i),
			       NULL_TREE, NULL_TREE), et);
	      v.lvalue = true;
	      return v;
	    }
	  tree idx = name == "first" ? isize_cst (0)
		     : build2 (MINUS_EXPR, v_int_type (), arr_field (a.t, "len"),
			       isize_cst (1));
	  if (flag_bounds_check && fc.unsafe_depth == 0)
	    {
	      /* As V words it.  */
	      tree empty = build2 (EQ_EXPR, boolean_type_node,
				   arr_field (a.t, "len"), isize_cst (0));
	      tree p = build_call_n (rt ("__v_panic"), 1,
				     build_v_string ("array." + name
						     + ": array is empty"));
	      SET_EXPR_LOCATION (p, loc);
	      fc.add (build3 (COND_EXPR, void_type_node, empty, p,
			      build_empty_stmt (loc)));
	    }
	  return index_array (fc, a, Value (idx, bt.int_), loc, false);
	}
      if (name == "len" && args.empty () && is_fixed)
	return Value (isize_cst (t->len), bt.int_);
      if ((name == "sort" || name == "sorted") && args.size () <= 1)
	{
	  if (!check_sort_args (fc, name, et, args, loc))
	    return error_value ();
	  bool copy = name == "sorted";
	  if (!copy && !sorts_in_place_ok (fc, r, call, name))
	    return error_value ();
	  Value target = r;
	  if (copy)
	    {
	      Value d = as_dynamic ();
	      tree c = addressable_tmp (fc, build_call_n
					 (rt ("__v_array_clone"), 2, d.t,
					  elem_size_tree (et)));
	      target = Value (c, dyn);
	      target.lvalue = true;
	      target.is_mut = true;
	    }
	  Expr *cond = args.empty () ? nullptr : args[0];
	  tree cmp;
	  tree sort_env = NULL_TREE;
	  if (cond && cond->kind == E_LAMBDA && cond->names.size () == 2)
	    {
	      /* |x, y| x > y  */
	      Expr *body = cond->a;
	      /* Rename by declaring the lambda parameters as a and b.  */
	      Expr *wrapped = body;
	      std::vector<std::string> names = cond->names;
	      for (auto &n : names)
		check_shadowing (fc, n, cond->loc, ShadowKind::lambda, et);
	      /* The variables of the function that the condition uses, as
		 the parameters of an enclosing lambda, which the comparator
		 reaches through their addresses in its context, as the
		 official compiler lets it.  */
	      std::vector<Capture> caps;
	      lambda_captures (fc, body, names, caps);
	      std::vector<VType *> cap_types;
	      std::vector<bool> cap_mut;
	      if (!caps.empty ())
		{
		  sort_env = fc.tmp (build_array_type_nelts (ptr_type_node,
							     caps.size ()));
		  v_mark_addressable (sort_env);
		  for (size_t i = 0; i < caps.size (); i++)
		    {
		      Expr id;
		      id.kind = E_IDENT;
		      id.name = caps[i].name;
		      id.loc = caps[i].loc;
		      Value cv = lower_expr (fc, &id);
		      if (!cv.ok ())
			return error_value ();
		      LocalVar *lv = fc.lookup_var (caps[i].name);
		      tree slot = build4 (ARRAY_REF, ptr_type_node, sort_env,
					  size_int (i), NULL_TREE, NULL_TREE);
		      fc.add (build2 (MODIFY_EXPR, ptr_type_node, slot,
				      fold_convert (ptr_type_node,
						    addr_of (fc, cv))));
		      cap_types.push_back (cv.type);
		      cap_mut.push_back (lv && lv->is_mut);
		    }
		}
	      /* Build a dedicated comparator binding the lambda names.  */
	      tree egt = gcc_type (et);
	      tree fntype = caps.empty ()
			    ? build_function_type_list (integer_type_node,
							ptr_type_node,
							ptr_type_node,
							NULL_TREE)
			    : build_function_type_list (integer_type_node,
							ptr_type_node,
							ptr_type_node,
							ptr_type_node,
							NULL_TREE);
	      static int counter2;
	      std::string nm = "__v_sort_lcmp_" + std::to_string (++counter2);
	      tree decl = new_function (nm, fntype, false, false);
	      Module *mod = fc.mod;
	      FileUnit *file = fc.file;
	      std::map<std::string, VType *> subst = fc.subst;
	      queue_job ([=] () {
		FnCtx c;
		c.mod = mod;
		c.file = file;
		c.subst = subst;
		c.fndecl = decl;
		c.ret = bt.i32;
		current_function_decl = decl;
		allocate_struct_function (decl, false);
		c.push_scope ();
		c.push_stmts ();
		tree pa = build_decl (UNKNOWN_LOCATION, PARM_DECL,
				      get_identifier ("pa"), ptr_type_node);
		tree pb = build_decl (UNKNOWN_LOCATION, PARM_DECL,
				      get_identifier ("pb"), ptr_type_node);
		DECL_ARG_TYPE (pa) = ptr_type_node;
		DECL_ARG_TYPE (pb) = ptr_type_node;
		DECL_CONTEXT (pa) = decl;
		DECL_CONTEXT (pb) = decl;
		DECL_CHAIN (pa) = pb;
		DECL_ARGUMENTS (decl) = pa;
		tree pt = build_pointer_type (egt);
		tree va = c.make_var (pt, nullptr);
		tree vb = c.make_var (pt, nullptr);
		c.add (build2 (MODIFY_EXPR, pt, va, fold_convert (pt, pa)));
		c.add (build2 (MODIFY_EXPR, pt, vb, fold_convert (pt, pb)));
		/* The captured variables, through the addresses in the
		   context.  */
		if (!caps.empty ())
		  {
		    tree pc = build_decl (UNKNOWN_LOCATION, PARM_DECL,
					  get_identifier ("pc"),
					  ptr_type_node);
		    DECL_ARG_TYPE (pc) = ptr_type_node;
		    DECL_CONTEXT (pc) = decl;
		    DECL_CHAIN (pb) = pc;
		    tree envp = fold_convert (build_pointer_type
						(ptr_type_node), pc);
		    c.push_scope ();
		    for (size_t i = 0; i < caps.size (); i++)
		      {
			tree cpt = build_pointer_type (gcc_type (cap_types[i]));
			tree cv = c.make_var (cpt, nullptr);
			tree ref = build_fold_indirect_ref
				     (fold_build_pointer_plus
					(envp, size_int (i * POINTER_SIZE_UNITS)));
			c.add (build2 (MODIFY_EXPR, cpt, cv,
				       fold_convert (cpt, ref)));
			LocalVar *lv = c.declare (caps[i].name, cap_types[i],
						  cv, cap_mut[i], caps[i].loc);
			lv->is_ref = true;
		      }
		  }
		auto eval = [&] (tree x, tree y) -> tree {
		  c.push_scope ();
		  LocalVar *l1 = c.declare (names[0], et, x, false,
					    UNKNOWN_LOCATION);
		  l1->is_ref = true;
		  LocalVar *l2 = c.declare (names[1], et, y, false,
					    UNKNOWN_LOCATION);
		  l2->is_ref = true;
		  Value v = lower_expr (c, wrapped, bt.bool_);
		  v = convert_to (c, v, bt.bool_, wrapped->loc);
		  c.pop_scope ();
		  return v.ok () ? v.t : boolean_false_node;
		};
		tree before = eval (va, vb);
		tree after = eval (vb, va);
		tree res = DECL_RESULT (decl);
		/* 1 when the second element goes first, as the sort tests.  */
		tree rv = build3 (COND_EXPR, integer_type_node, after,
				  integer_one_node,
				  build3 (COND_EXPR, integer_type_node, before,
					  build_int_cst (integer_type_node, -1),
					  integer_zero_node));
		c.add (build1 (RETURN_EXPR, void_type_node,
			       build2 (MODIFY_EXPR, integer_type_node, res,
				       rv)));
		tree body = c.pop_stmts ();
		finish_function (decl, body, c.vars);
	      });
	      cmp = build_fold_addr_expr (decl);
	    }
	  else
	    cmp = sort_compare_fn (fc, et, cond, false);
	  /* The sort of the array at ADDR, with the comparator's context if
	     it has one.  */
	  auto sort_call = [&] (tree addr) {
	    if (sort_env)
	      return build_call_n (rt ("__v_array_sort_ctx"), 4, addr,
				   elem_size_tree (et), cmp,
				   build_fold_addr_expr (sort_env));
	    return build_call_n (rt ("__v_array_sort"), 3, addr,
				 elem_size_tree (et), cmp);
	  };
	  if (is_fixed && !copy)
	    {
	      /* Sort the fixed array in place through a temporary view.  */
	      tree addr = addr_of (fc, target);
	      tree view = fc.tmp (gcc_array_type ());
	      v_mark_addressable (view);
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (view), view,
			      build_constructor (gcc_array_type (), NULL)));
	      fc.add (build2 (MODIFY_EXPR, ptr_type_node,
			      arr_field (view, "data"),
			      fold_convert (ptr_type_node, addr)));
	      fc.add (build2 (MODIFY_EXPR, v_int_type (),
			      arr_field (view, "len"), isize_cst (t->len)));
	      fc.add (build2 (MODIFY_EXPR, v_int_type (),
			      arr_field (view, "cap"), isize_cst (t->len)));
	      fc.add (sort_call (build_fold_addr_expr (view)));
	      return Value (build_empty_stmt (loc), bt.void_);
	    }
	  fc.add (sort_call (addr_of (fc, target)));
	  if (copy)
	    return Value (target.t, dyn);
	  return Value (build_empty_stmt (loc), bt.void_);
	}
      if ((name == "sort_with_compare" || name == "sorted_with_compare")
	  && args.size () == 1)
	{
	  /* sorted_with_compare sorts a copy, as the official builtin
	     module's does.  */
	  bool sorted = name == "sorted_with_compare";
	  if (!sorted && !sorts_in_place_ok (fc, r, call, name))
	    return error_value ();
	  /* The compare function takes two pointers to elements, which
	     also gives a generic function literal its type arguments.  */
	  VType *cft = fn_type ({ ptr_to (et), ptr_to (et) },
				{ false, false }, bt.int_, false, false);
	  Value fv = lower_expr (fc, args[0], cft);
	  /* The official compiler declares the parameter fn (voidptr,
	     voidptr) int, which takes a function comparing references to
	     any type, read as the elements.  gvc refuses that outside
	     issue-compatible mode.  */
	  bool unused = false;
	  if (fv.ok () && unalias (fv.type)->kind == TK_FN
	      && !fn_types_compatible (fv.type, cft, &unused)
	      && fn_types_compatible (fv.type,
				      fn_type ({ bt.voidptr, bt.voidptr },
					       { false, false }, bt.int_,
					       false, false), &unused))
	    {
	      if (stricter_rule (args[0]->loc, Upstream::none,
				 "%qs cannot compare the elements of an "
				 "array of %qs: it would read them as "
				 "another type", fv.type->name.c_str (),
				 et->name.c_str ()))
		return error_value ();
	      fv = Value (fold_convert (gcc_type (cft), fv.t), cft);
	    }
	  /* The elements are those of a mutable array, or of a copy, so that a
	     comparison may take them as `mut`, as with that compiler.  */
	  else if (fv.ok () && unalias (fv.type)->kind == TK_FN
		   && fn_types_compatible (fv.type, cft, &unused) && !unused)
	    fv = Value (fold_convert (gcc_type (cft), fv.t), cft);
	  else if (fv.ok ())
	    fv = convert_to (fc, fv, cft, args[0]->loc);
	  if (!fv.ok ())
	    return fv;
	  if (sorted)
	    {
	      Value d = as_dynamic ();
	      tree c = save_to_tmp (fc, build_call_n (rt ("__v_array_clone"),
						      2, d.t,
						      elem_size_tree (et)));
	      v_mark_addressable (c);
	      fc.add (build_call_n (rt ("__v_array_sort"), 3,
				    build_fold_addr_expr (c),
				    elem_size_tree (et),
				    fold_convert (ptr_type_node, fv.t)));
	      return Value (c, dyn);
	    }
	  fc.add (build_call_n (rt ("__v_array_sort"), 3, addr_of (fc, r),
				elem_size_tree (et),
				fold_convert (ptr_type_node, fv.t)));
	  return Value (build_empty_stmt (loc), bt.void_);
	}
      if (name == "clone" && args.empty ())
	return clone_array_deep (as_dynamic (), et, dyn);
      /* The unsafe methods of the official builtin module's array:
	 clone_to_depth, repeat_to_depth and pointers.  The kinds of the
	 nested elements, 'a' for arrays and 's' for strings, say what the
	 depth clones.  */
      auto unsafe_method = [&] () {
	if (!unsafe_calls_ok (fc))
	  stricter_rule (loc, Upstream::warning, "method %<array.%s%> must "
			 "be called from an %<unsafe%> block", name.c_str ());
      };
      auto elem_kinds = [&] () -> tree {
	std::string k;
	for (VType *x = unalias (et); x; x = unalias (x->elem))
	  {
	    if (x->kind == TK_STRING)
	      k += 's';
	    if (x->kind != TK_ARRAY)
	      break;
	    k += 'a';
	  }
	return build_string_literal (k.size () + 1, k.c_str ());
      };
      auto int_arg = [&] (size_t i) -> Value {
	return convert_to (fc, lower_expr (fc, args[i], bt.int_), bt.int_,
			   loc);
      };
      if (name == "clone_to_depth" && args.size () == 1)
	{
	  unsafe_method ();
	  Value depth = int_arg (0);
	  if (!depth.ok ())
	    return depth;
	  Value d = as_dynamic ();
	  /* As in the official compiler, its result is an untyped array.  */
	  return Value (build_call_n (rt ("__v_array_clone_depth"), 4, d.t,
				      elem_size_tree (et), depth.t,
				      elem_kinds ()), array_of (bt.void_));
	}
      if (name == "repeat_to_depth" && args.size () == 2)
	{
	  unsafe_method ();
	  Value n = int_arg (0), depth = int_arg (1);
	  if (!n.ok () || !depth.ok ())
	    return error_value ();
	  Value d = as_dynamic ();
	  return Value (build_call_n (rt ("__v_array_repeat_depth"), 5, d.t,
				      n.t, elem_size_tree (et), depth.t,
				      elem_kinds ()), dyn);
	}
      if (name == "pointers" && args.empty ())
	{
	  unsafe_method ();
	  Value d = as_dynamic ();
	  return Value (build_call_n (rt ("__v_array_pointers"), 2, d.t,
				      elem_size_tree (et)),
			array_of (bt.voidptr));
	}
      if (name == "free" && args.empty () && !is_fixed)
	{
	  /* As the official builtin module's array.free, which is
	     @[unsafe].  */
	  if (!unsafe_calls_ok (fc))
	    stricter_rule (loc, Upstream::warning, "method %<array.free%> "
			   "must be called from an %<unsafe%> block");
	  /* As V's documentation has it, references to the fixed arrays that
	     an array holds stay valid after the array is freed: what they
	     refer to is left to the garbage collector.  */
	  if (holds_fixed_array (unalias (r.type)->elem)
	      && !opts.freestanding && flag_v_gc_mode == 0)
	    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (r.t), r.t,
			    zero_val (r.type).t));
	  else
	    fc.add (build_call_n (rt ("__v_array_free"), 1, addr_of (fc, r)));
	  return Value (build_empty_stmt (loc), bt.void_);
	}
      if (name == "reverse" && args.empty ())
	{
	  Value d = as_dynamic ();
	  return Value (build_call_n (rt ("__v_array_reverse"), 2, d.t,
				      elem_size_tree (et)), dyn);
	}
      if (name == "repeat" && args.size () == 1)
	{
	  Value n = convert_to (fc, lower_expr (fc, args[0], bt.int_), bt.int_,
				loc);
	  if (!n.ok ())
	    return n;
	  Value d = as_dynamic ();
	  return Value (build_call_n (rt ("__v_array_repeat"), 3, d.t, n.t,
				      elem_size_tree (et)), dyn);
	}
      if (name == "str" && args.empty ())
	return to_string (fc, r, loc);
      if (name == "join" && args.size () == 1 && unalias (et)->kind
						 == TK_STRING)
	{
	  Value sep = convert_to (fc, lower_expr (fc, args[0], bt.string),
				  bt.string, loc);
	  if (!sep.ok ())
	    return sep;
	  Value d = as_dynamic ();
	  return Value (build_call_n (rt ("__v_array_join"), 2, d.t, sep.t),
			bt.string);
	}
      if (name == "bytestr" && args.empty () && unalias (et) == bt.u8)
	{
	  Value d = as_dynamic ();
	  return Value (build_call_n (rt ("__v_bytes_to_string"), 1, d.t),
			bt.string);
	}
      if (name == "string" && args.empty () && unalias (et)->is_rune)
	{
	  Value d = as_dynamic ();
	  return Value (build_call_n (rt ("__v_runes_to_string"), 1, d.t),
			bt.string);
	}
      if (is_fixed && name == "to_fixed_size")
	return r;
      if (!is_fixed && name == "to_fixed_size")
	{
	  error_at (loc, "%<to_fixed_size%> needs an array literal");
	  return error_value ();
	}
      /* Mutating methods need an lvalue.  */
      if (!is_fixed)
	{
	  auto need_mut = [&] () -> tree {
	    if (!r.lvalue)
	      {
		error_at (loc, "%qs needs a mutable array", name.c_str ());
		return error_mark_node;
	      }
	    if (!r.is_mut && fc.unsafe_depth == 0)
	      error_at (loc, "%qs is immutable, declare it with %<mut%>",
			expr_to_string (call->a->a).c_str ());
	    /* Methods that change the elements in place.  */
	    if (name == "insert" || name == "prepend" || name == "delete"
		|| name == "delete_many" || name == "reverse_in_place")
	      check_alias_elements (fc, call->a->a);
	    return addr_of (fc, r);
	  };
	  if (name == "push" && args.size () == 1)
	    {
	      Value v = lower_expr (fc, args[0], et);
	      if (!v.ok ())
		return v;
	      return array_push (fc, r, v, loc, false);
	    }
	  /* reset, unsafe in the official builtin module: zeros in the
	     elements.  */
	  if (name == "reset" && args.empty ())
	    {
	      if (!unsafe_calls_ok (fc))
		stricter_rule (loc, Upstream::warning, "method %<array.reset%> "
			       "must be called from an %<unsafe%> block");
	      tree a = need_mut ();
	      if (a == error_mark_node)
		return error_value ();
	      return Value (build_call_n (rt ("__v_array_reset"), 2, a,
					  elem_size_tree (et)), bt.void_);
	    }
	  if (name == "push_many" && args.size () == 2)
	    {
	      if (!unsafe_calls_ok (fc))
		stricter_rule (loc, Upstream::warning, "method "
			       "%<array.push_many%> must be called from an "
			       "%<unsafe%> block");
	      tree a = need_mut ();
	      Value p = lower_expr (fc, args[0]);
	      Value n = convert_to (fc, lower_expr (fc, args[1], bt.int_),
				    bt.int_, loc);
	      if (!p.ok () || !n.ok ())
		return error_value ();
	      return Value (build_call_n (rt ("__v_array_push_many"), 4, a,
					  fold_convert (ptr_type_node, p.t),
					  n.t, elem_size_tree (et)), bt.void_);
	    }
	  if ((name == "insert" || name == "prepend")
	      && args.size () == (name == "insert" ? 2u : 1u))
	    {
	      tree a = need_mut ();
	      if (a == error_mark_node)
		return error_value ();
	      tree idx = isize_cst (0);
	      Expr *ve = args.back ();
	      if (name == "insert")
		{
		  Value i = convert_to (fc, lower_expr (fc, args[0], bt.int_),
					bt.int_, loc);
		  if (!i.ok ())
		    return i;
		  idx = i.t;
		}
	      bool spread = ve->kind == E_SPREAD;
	      /* As with the official compiler, an array inserted is typed by
		 itself, a literal one too.  */
	      Expr *src = spread ? ve->a : ve;
	      while (src->kind == E_PAREN)
		src = src->a;
	      Value v = lower_expr (fc, spread ? ve->a : ve,
				    spread || src->kind == E_ARRAY_LIT ? nullptr
				    : et);
	      if (!v.ok ())
		return v;
	      /* As V's documentation has it, the elements of an array spread
		 into an array of interfaces are converted one by one, also
		 without `...` where the array is no such interface value
		 itself, as with the official compiler.  */
	      VType *vu = unalias (v.type);
	      /* As with the official compiler, the elements of a fixed array
		 of the elements too.  */
	      bool fixed_many = vu->kind == TK_FIXED && vu->elem
				&& unalias (vu->elem) == unalias (et)
				&& unalias (et) != vu;
	      bool many = spread || vu->kind == TK_ARRAY || fixed_many;
	      if (fixed_many)
		{
		  tree addr;
		  if (v.lvalue)
		    addr = addr_of (fc, v);
		  else
		    {
		      tree t = save_to_tmp (fc, v.t);
		      v_mark_addressable (t);
		      addr = build_fold_addr_expr (t);
		    }
		  return Value (build_call_n (rt ("__v_array_insert_many"), 5, a,
					      idx, fold_convert (ptr_type_node,
								 addr),
					      isize_cst (vu->len),
					      elem_size_tree (et)), bt.void_);
		}
	      if (many && elems_to_iface (v.type, et)
		  && (spread || !holds_whole (v.type, et)))
		{
		  v = array_to_ifaces (fc, v, dyn, loc);
		  if (!v.ok ())
		    return v;
		  vu = unalias (v.type);
		}
	      else if (!spread && vu->kind == TK_ARRAY
		       && unalias (et)->kind == TK_IFACE)
		many = false;
	      if (many && (vu->kind != TK_ARRAY
			   || unalias (vu->elem) != unalias (et)))
		{
		  error_at (loc, "cannot %s %qs to %qs", name.c_str (),
			    v.type->name.c_str (), dyn->name.c_str ());
		  return error_value ();
		}
	      if (many)
		{
		  tree s = save_to_tmp (fc, v.t);
		  return Value (build_call_n (rt ("__v_array_insert_many"), 5, a,
					      idx, arr_field (s, "data"),
					      arr_field (s, "len"),
					      elem_size_tree (et)), bt.void_);
		}
	      Value c = stored_value (fc, v, et, loc);
	      if (!c.ok ())
		return c;
	      tree tmp = addressable_tmp (fc, c.t);
	      return Value (build_call_n (rt ("__v_array_insert"), 4, a, idx,
					  build_fold_addr_expr (tmp),
					  elem_size_tree (et)), bt.void_);
	    }
	  if (name == "delete" && args.size () == 1)
	    {
	      tree a = need_mut ();
	      Value i = convert_to (fc, lower_expr (fc, args[0], bt.int_),
				    bt.int_, loc);
	      if (!i.ok () || a == error_mark_node)
		return error_value ();
	      return Value (build_call_n (rt ("__v_array_delete"), 4, a, i.t,
					  isize_cst (1), elem_size_tree (et)),
			    bt.void_);
	    }
	  if (name == "delete_many" && args.size () == 2)
	    {
	      tree a = need_mut ();
	      Value i = convert_to (fc, lower_expr (fc, args[0], bt.int_),
				    bt.int_, loc);
	      Value n = convert_to (fc, lower_expr (fc, args[1], bt.int_),
				    bt.int_, loc);
	      if (!i.ok () || !n.ok () || a == error_mark_node)
		return error_value ();
	      return Value (build_call_n (rt ("__v_array_delete"), 4, a, i.t,
					  n.t, elem_size_tree (et)), bt.void_);
	    }
	  if (name == "delete_last" && args.empty ())
	    {
	      tree a = need_mut ();
	      if (a == error_mark_node)
		return error_value ();
	      return Value (build_call_n (rt ("__v_array_delete_last"), 2, a,
					  elem_size_tree (et)), bt.void_);
	    }
	  if (name == "clear" && args.empty ())
	    {
	      tree a = need_mut ();
	      if (a == error_mark_node)
		return error_value ();
	      return Value (build_call_n (rt ("__v_array_clear"), 1, a),
			    bt.void_);
	    }
	  /* try_push(x), try_insert(i, x): add an element if the array has
	     room for it, as the official builtin module's do.  */
	  if ((name == "try_push" && args.size () == 1)
	      || (name == "try_insert" && args.size () == 2))
	    {
	      tree a = need_mut ();
	      tree idx = NULL_TREE;
	      if (name == "try_insert")
		{
		  Value i = convert_to (fc, lower_expr (fc, args[0], bt.int_),
					bt.int_, loc);
		  if (!i.ok ())
		    return i;
		  idx = i.t;
		}
	      Value v = convert_to (fc, lower_expr (fc, args.back (), et), et,
				    loc);
	      if (!v.ok () || a == error_mark_node)
		return error_value ();
	      tree tmp = build_fold_addr_expr (addressable_tmp (fc, v.t));
	      tree c = idx ? build_call_n (rt ("__v_array_try_insert"), 4, a, idx,
					   tmp, elem_size_tree (et))
			   : build_call_n (rt ("__v_array_try_push"), 3, a, tmp,
					   elem_size_tree (et));
	      return Value (fold_convert (gcc_type (bt.bool_), c), bt.bool_);
	    }
	  if (name == "pop_left" && args.empty ())
	    {
	      tree a = need_mut ();
	      if (a == error_mark_node)
		return error_value ();
	      tree out = fc.tmp (gcc_type (et));
	      v_mark_addressable (out);
	      fc.add (build_call_n (rt ("__v_array_pop_left"), 3, a,
				    build_fold_addr_expr (out),
				    elem_size_tree (et)));
	      return Value (out, et);
	    }
	  if ((name == "drop" || name == "ensure_cap") && args.size () == 1)
	    {
	      tree a = need_mut ();
	      Value n = convert_to (fc, lower_expr (fc, args[0], bt.int_),
				    bt.int_, loc);
	      if (!n.ok () || a == error_mark_node)
		return error_value ();
	      return Value (build_call_n (rt (name == "drop"
					      ? "__v_array_drop"
					      : "__v_array_ensure_cap"), 3, a,
					  n.t, elem_size_tree (et)),
			    bt.void_);
	    }
	  if (name == "trim" && args.size () == 1)
	    {
	      tree a = need_mut ();
	      Value n = convert_to (fc, lower_expr (fc, args[0], bt.int_),
				    bt.int_, loc);
	      if (!n.ok () || a == error_mark_node)
		return error_value ();
	      return Value (build_call_n (rt ("__v_array_trim"), 2, a, n.t),
			    bt.void_);
	    }
	  if (name == "pop" && args.empty ())
	    {
	      tree a = need_mut ();
	      if (a == error_mark_node)
		return error_value ();
	      tree out = fc.tmp (gcc_type (et));
	      v_mark_addressable (out);
	      fc.add (build_call_n (rt ("__v_array_pop"), 3, a,
				    build_fold_addr_expr (out),
				    elem_size_tree (et)));
	      return Value (out, et);
	    }
	  if (name == "reverse_in_place" && args.empty ())
	    {
	      tree a = need_mut ();
	      if (a == error_mark_node)
		return error_value ();
	      return Value (build_call_n (rt ("__v_array_reverse_in_place"), 2,
					  a, elem_size_tree (et)), bt.void_);
	    }
	  if (name == "grow_cap" && args.size () == 1)
	    {
	      tree a = need_mut ();
	      Value n = convert_to (fc, lower_expr (fc, args[0], bt.int_),
				    bt.int_, loc);
	      if (!n.ok () || a == error_mark_node)
		return error_value ();
	      return Value (build_call_n (rt ("__v_array_ensure_cap"), 3, a,
					  build2 (PLUS_EXPR, v_int_type (),
						  arr_field (r.t, "len"),
						  n.t),
					  elem_size_tree (et)), bt.void_);
	    }
	  /* grow_len(n): n more elements, zeroed, as the official builtin
	     module's array.grow_len.  */
	  if (name == "grow_len" && args.size () == 1)
	    {
	      if (!unsafe_calls_ok (fc))
		stricter_rule (loc, Upstream::warning, "method "
			       "%<array.grow_len%> must be called from an "
			       "%<unsafe%> block");
	      tree a = need_mut ();
	      Value n = convert_to (fc, lower_expr (fc, args[0], bt.int_),
				    bt.int_, loc);
	      if (!n.ok () || a == error_mark_node)
		return error_value ();
	      tree ap = save_to_tmp (fc, a);
	      tree nn = save_to_tmp (fc, n.t);
	      tree len = arr_field (build_simple_mem_ref (ap), "len");
	      fc.add (build_call_n (rt ("__v_array_ensure_cap"), 3, ap,
				    build2 (PLUS_EXPR, v_int_type (), len, nn),
				    elem_size_tree (et)));
	      return Value (build2 (MODIFY_EXPR, TREE_TYPE (len), len,
				    build2 (PLUS_EXPR, TREE_TYPE (len), len,
					    nn)), bt.void_);
	    }
	}
      *handled = false;
      return error_value ();
    }
  /* But an interface that declares str() dispatches it.  */
  bool iface_str = false;
  if (t->kind == TK_IFACE)
    {
      resolve_iface (t);
      for (auto &m : t->iface->methods)
	if (m.name == "str")
	  iface_str = true;
    }
  if (name == "str" && args.empty () && t->kind != TK_STRUCT
      && t->kind != TK_STRING && !iface_str
      && !find_method (r.type, "str", nullptr))
    return to_string (fc, r, loc);
  if (t->kind == TK_OPTION && name == "str" && args.empty ())
    return to_string (fc, r, loc);
  *handled = false;
  return error_value ();
}

/* ---------------------------------------------------------------------
   spawn.  */

/* Mark the threads that E starts whose handles are discarded with the value
   of E, also inside of arrays and structs.  */

void
discard_threads (Expr *e)
{
  if (!e)
    return;
  auto last = [] (Block *b) {
    if (b && !b->stmts.empty () && b->stmts.back ()->kind == S_EXPR)
      discard_threads (b->stmts.back ()->expr);
  };
  switch (e->kind)
    {
    case E_SPAWN:
      e->discarded = true;
      break;
    case E_PAREN: case E_DUMP: case E_PREFIX:
      discard_threads (e->a);
      break;
    case E_INFIX:
      discard_threads (e->a);
      discard_threads (e->b);
      break;
    case E_ARRAY_LIT: case E_STRUCT_INIT:
      for (Expr *a : e->args)
	discard_threads (a);
      break;
    case E_UNSAFE:
      last (e->block);
      break;
    case E_IF:
      for (auto &b : e->ifs)
	last (b.body);
      break;
    case E_MATCH:
      for (auto &b : e->matches)
	last (b.body);
      break;
    default:
      break;
    }
}

/* The method drop() of T, which releases what a value of it holds, or
   null.  */

static FnInfo *
drop_method (VType *t)
{
  if (t->kind != TK_ALIAS && t->kind != TK_STRUCT && t->kind != TK_SUM
      && t->kind != TK_ENUM)
    return nullptr;
  std::vector<std::string> path;
  FnInfo *m = find_method (t, "drop", nullptr, &path);
  if (!m || !path.empty () || (m->is_generic && !m->generic_of))
    return nullptr;
  resolve_fn (m);
  return m->params.empty () && m->recv_ptr
	 && (!m->ret || unalias (m->ret)->kind == TK_VOID) ? m : nullptr;
}

/* Whether a value of T has something to release: a method drop(), or a part
   with one, or a thread to join.  References own nothing.  */

static bool
needs_drop (VType *t, std::set<VType *> &seen)
{
  VType *u = t ? unalias (t) : nullptr;
  if (!u || is_error (u) || !seen.insert (t).second)
    return false;
  if (drop_method (t))
    return true;
  switch (u->kind)
    {
    case TK_STRUCT:
      if (u->is_c || !u->st || u->st->is_union)
	return false;
      resolve_struct (u);
      for (auto &f : u->st->fields)
	if (needs_drop (f.type, seen))
	  return true;
      return false;
    case TK_SUM:
      for (VType *v : sum_variants (u))
	if (needs_drop (v, seen))
	  return true;
      return false;
    case TK_ARRAY: case TK_FIXED: case TK_OPTION: case TK_RESULT:
      return needs_drop (u->elem, seen);
    case TK_MAP:
      return needs_drop (u->elem2, seen);
    case TK_TUPLE:
      for (VType *x : u->elems)
	if (needs_drop (x, seen))
	  return true;
      return false;
    case TK_THREAD: case TK_IFACE:
      return true;
    default:
      return false;
    }
}

static bool
needs_drop (VType *t)
{
  std::set<VType *> seen;
  return needs_drop (t, seen);
}

/* A function that releases the value of T that its argument refers to, as
   the official compiler does: with the method drop() of T, or else those
   of its parts.  */

static tree
drop_fn (VType *t)
{
  static std::map<VType *, tree> known;
  static int counter;
  tree &fn = known[t];
  if (fn)
    return fn;
  fn = new_function ("__v_drop_" + std::to_string (++counter),
		     build_function_type_list (void_type_node, ptr_type_node,
					       NULL_TREE), false, false);
  tree decl = fn;
  queue_job ([=] () {
    current_function_decl = decl;
    allocate_struct_function (decl, false);
    tree p = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("p"),
			 ptr_type_node);
    DECL_ARG_TYPE (p) = ptr_type_node;
    DECL_CONTEXT (p) = decl;
    DECL_ARGUMENTS (decl) = p;
    VType *u = unalias (t);
    tree ref = build_simple_mem_ref (fold_convert
				       (build_pointer_type (gcc_type (t)), p));
    tree body = alloc_stmt_list ();
    auto add = [&] (tree s) {
      append_to_statement_list_force (s, &body);
    };
    auto part = [&] (tree place, VType *pt) -> tree {
      return build_call_expr (drop_fn (pt), 1,
			      fold_convert (ptr_type_node,
					    build_fold_addr_expr (place)));
    };
    auto when = [&] (tree cond, tree s) {
      add (build3 (COND_EXPR, void_type_node, cond, s,
		   build_empty_stmt (UNKNOWN_LOCATION)));
    };
    if (FnInfo *m = drop_method (t))
      {
	tree d = get_fn_decl (m);
	tree at = TREE_VALUE (TYPE_ARG_TYPES (TREE_TYPE (d)));
	add (build_call_expr (d, 1, fold_convert (at, p)));
      }
    else
      switch (u->kind)
	{
	case TK_STRUCT:
	  complete_struct (u);
	  for (auto &f : u->st->fields)
	    if (f.field && needs_drop (f.type))
	      add (part (build3 (COMPONENT_REF, TREE_TYPE (f.field), ref,
				 f.field, NULL_TREE), f.type));
	  break;
	case TK_SUM:
	  {
	    const std::vector<VType *> &vs = sum_variants (u);
	    for (size_t i = 0; i < vs.size (); i++)
	      if (vs[i] && needs_drop (vs[i]))
		if (tree pl = v_sum_payload (ref, u, (int) i))
		  when (build2 (EQ_EXPR, boolean_type_node, v_sum_tag (ref),
				build_int_cst (unsigned_type_node, i)),
			part (pl, vs[i]));
	    break;
	  }
	case TK_ARRAY:
	  add (build_call_n (rt ("__v_drop_elems"), 4,
			     component (ref, "data"), component (ref, "len"),
			     elem_size_tree (u->elem),
			     build_fold_addr_expr (drop_fn (u->elem))));
	  break;
	case TK_FIXED:
	  add (build_call_n (rt ("__v_drop_elems"), 4, p, isize_cst (u->len),
			     elem_size_tree (u->elem),
			     build_fold_addr_expr (drop_fn (u->elem))));
	  break;
	case TK_MAP:
	  add (build_call_n (rt ("__v_drop_map"), 2,
			     fold_convert (ptr_type_node, ref),
			     build_fold_addr_expr (drop_fn (u->elem2))));
	  break;
	case TK_OPTION: case TK_RESULT:
	  {
	    tree st = component (ref, "state");
	    when (build2 (EQ_EXPR, boolean_type_node, st,
			  build_int_cst (TREE_TYPE (st), 0)),
		  part (component (ref, "data"), u->elem));
	    break;
	  }
	case TK_TUPLE:
	  {
	    tree f = TYPE_FIELDS (gcc_type (u));
	    for (size_t i = 0; i < u->elems.size () && f;
		 i++, f = DECL_CHAIN (f))
	      if (needs_drop (u->elems[i]))
		add (part (build3 (COMPONENT_REF, TREE_TYPE (f), ref, f,
				   NULL_TREE), u->elems[i]));
	    break;
	  }
	case TK_IFACE:
	  add (build_call_n (rt ("__v_drop_iface"), 1, p));
	  break;
	case TK_THREAD:
	  {
	    /* Joined, and its result released: what the handle refers to
	       starts like the context that lower_spawn makes.  */
	    tree hdr = make_node (RECORD_TYPE);
	    tree th = build_decl (UNKNOWN_LOCATION, FIELD_DECL,
				  get_identifier ("th"), ptr_type_node);
	    DECL_CONTEXT (th) = hdr;
	    VType *rt_ = u->elem;
	    tree res = NULL_TREE;
	    if (rt_ && unalias (rt_)->kind != TK_VOID)
	      {
		res = build_decl (UNKNOWN_LOCATION, FIELD_DECL,
				  get_identifier ("res"), gcc_type (rt_));
		DECL_CONTEXT (res) = hdr;
		DECL_CHAIN (th) = res;
	      }
	    TYPE_FIELDS (hdr) = th;
	    layout_type (hdr);
	    tree h = build_simple_mem_ref (fold_convert
					     (build_pointer_type (hdr), ref));
	    tree some = alloc_stmt_list ();
	    append_to_statement_list_force
	      (build_call_n (rt ("__v_thread_join"), 1,
			     build3 (COMPONENT_REF, ptr_type_node, h, th,
				     NULL_TREE)), &some);
	    if (res && needs_drop (rt_))
	      append_to_statement_list_force
		(part (build3 (COMPONENT_REF, TREE_TYPE (res), h, res,
			       NULL_TREE), rt_), &some);
	    when (build2 (NE_EXPR, boolean_type_node,
			  fold_convert (ptr_type_node, ref),
			  null_pointer_node), some);
	    break;
	  }
	default:
	  break;
	}
    std::vector<tree> vars;
    finish_function (decl, body, vars);
  });
  return decl;
}

Value
lower_spawn (FnCtx &fc, Expr *e)
{
  Expr *c = e->a;
  if (c->kind != E_CALL)
    {
      error_at (e->loc, "%<spawn%> needs a function call");
      return error_value ();
    }
  if (tree t = ctfe_forbid (fc, e->loc, "start threads"))
    fc.add (t);
  /* Evaluate the callee: a function, a method with its receiver, or a
     function value.  */
  FnInfo *f = nullptr;
  Value recv;
  bool have_recv = false;
  Value fval;
  Expr *callee = c->a;
  if (callee->kind == E_IDENT && !fc.lookup_var (callee->name))
    f = find_fn_named (fc, callee->name);
  else if (callee->kind == E_SELECTOR)
    {
      Expr *a = callee->a;
      if (a->kind == E_IDENT && !fc.lookup_var (a->name) && fc.file)
	{
	  FileScope &fs = file_scope (fc.file);
	  auto it = fs.aliases.find (a->name);
	  if (it != fs.aliases.end ())
	    {
	      auto ft = it->second->fns.find (callee->name);
	      if (ft != it->second->fns.end ())
		f = ft->second;
	    }
	  if (a->name == "C")
	    if (FnInfo *cf = find_c_fn (fc.mod, callee->name))
	      f = cf;
	}
      if (!f)
	{
	  /* x.method(...)  */
	  bool is_shared = false;
	  if (a->kind == E_IDENT)
	    {
	      LocalVar *lv = fc.lookup_var (a->name);
	      is_shared = lv && lv->is_shared;
	    }
	  if (is_shared)
	    {
	      LocalVar *lv = fc.lookup_var (a->name);
	      FnInfo *m = find_method (lv->type, callee->name, nullptr);
	      if (m && (resolve_fn (m), m->recv_shared))
		{
		  f = m;
		  recv = Value (lv->decl, shared_of (lv->type));
		  have_recv = true;
		}
	    }
	  if (!f)
	    {
	      Value r = lower_lvalue (fc, a);
	      if (!r.ok ())
		return r;
	      VType *rt0 = r.type;
	      while (unalias (rt0)->kind == TK_PTR)
		rt0 = unalias (rt0)->elem;
	      FnInfo *m = find_method (rt0, callee->name, nullptr);
	      if (m)
		{
		  f = m;
		  recv = r;
		  have_recv = true;
		}
	      else if (unalias (rt0)->kind == TK_IFACE)
		{
		  /* A method of an interface: the thread calls the method
		     bound to the value, as with the official compiler.  */
		  fval = lower_expr (fc, callee);
		  if (!fval.ok ())
		    return fval;
		}
	      else
		{
		  Value fv = field_access (fc, r, callee->name, c->loc, true);
		  if (fv.ok () && !union_read_ok (fc, fv, c->loc))
		    return error_value ();
		  if (fv.ok () && unalias (fv.type)->kind == TK_FN)
		    fval = fv;
		  else
		    {
		      error_at (c->loc, "unknown method %qs", callee->name.c_str ());
		      return error_value ();
		    }
		}
	    }
	}
    }
  /* spawn print(x), and the other printing builtins, as with the
     official compiler: the thread prints the string that X makes now.  */
  int print_fd = 0;
  bool print_nl = false;
  if (!f && callee->kind == E_IDENT && !fc.lookup_var (callee->name))
    {
      const std::string &n = callee->name;
      if (n == "print" || n == "println")
	print_fd = 1;
      else if (n == "eprint" || n == "eprintln")
	print_fd = 2;
      print_nl = n == "println" || n == "eprintln";
    }
  /* A closure made to be called by the thread, which nothing else has, is
     released once the thread has called it, as the official compiler
     does.  */
  bool release_callee = false;
  if (!f && !fval.ok () && !print_fd)
    {
      release_callee = fresh_closure_value_p (fc, callee);
      fval = lower_expr (fc, callee);
      if (!fval.ok ())
	return fval;
      if (unalias (fval.type)->kind != TK_FN)
	{
	  error_at (c->loc, "%<spawn%> needs a function call");
	  return error_value ();
	}
    }
  /* The instance of a generic one is checked below.  */
  if (f && !(f->is_generic && !f->generic_of))
    check_unsafe_call (fc, f, c->loc);
  if (f && f->is_generic && !f->generic_of)
    {
      /* The instance that the call infers or names, through a normal call
	 lowering in a discarded context.  */
      fc.last_instance = nullptr;
      fc.push_stmts ();
      size_t pending = fc.after_call.size ();
      Value probe = call_fn (fc, f, have_recv ? &recv : nullptr, c->args,
			     c->loc, nullptr, c);
      fc.after_call.resize (pending);
      fc.pop_stmts ();
      if (!probe.ok ())
	return error_value ();
      if (!fc.last_instance)
	{
	  error_at (c->loc, "cannot infer the type arguments of %qs",
		    f->name.c_str ());
	  return error_value ();
	}
      f = fc.last_instance;
    }
  /* Collect the argument trees in this context.  */
  vec<tree, va_gc> *av = NULL;
  VType *ret;
  tree fnaddr;
  if (print_fd)
    {
      if (c->args.size () != 1)
	{
	  error_at (c->loc, "%qs takes one argument", callee->name.c_str ());
	  return error_value ();
	}
      Value v = lower_expr (fc, c->args[0], bt.string);
      if (!v.ok ())
	return v;
      if (refuse_char_print (v, callee->name.c_str (), c->loc))
	return error_value ();
      Value s = to_string (fc, v, c->loc);
      if (!s.ok ())
	return s;
      vec_safe_push (av, s.t);
      vec_safe_push (av, build_int_cst (integer_type_node, print_fd));
      vec_safe_push (av, build_int_cst (integer_type_node, print_nl));
      ret = bt.void_;
      fnaddr = build_fold_addr_expr (rt ("__v_print"));
    }
  else if (f)
    {
      resolve_fn (f);
      if (have_recv)
	{
	  if (f->recv_shared)
	    vec_safe_push (av, recv.t);
	  else
	    {
	      std::vector<std::string> path;
	      FnInfo *probe = find_method (recv.type, f->name, nullptr, &path);
	      if (probe != f)
		path.clear ();
	      bool saved_recv = fc.spawn_args;
	      fc.spawn_args = true;
	      tree ra = receiver_arg (fc, f, recv, c->loc, path);
	      fc.spawn_args = saved_recv;
	      if (ra == error_mark_node)
		return error_value ();
	      vec_safe_push (av, ra);
	    }
	}
      bool saved = fc.spawn_args;
      fc.spawn_args = true;
      bool args_ok = lower_args (fc, f, c->args, c->loc, av);
      fc.spawn_args = saved;
      if (!args_ok)
	return error_value ();
      ret = f->ret;
      fnaddr = build_fold_addr_expr (get_fn_decl (f));
    }
  else
    {
      VType *ft = unalias (fval.type);
      FnInfo tmp;
      tmp.name = "function";
      tmp.params = ft->params;
      tmp.param_mut = ft->param_mut;
      tmp.ret = ft->ret;
      tmp.variadic = ft->variadic;
      tmp.resolved = true;
      bool saved = fc.spawn_args;
      fc.spawn_args = true;
      bool args_ok = lower_args (fc, &tmp, c->args, c->loc, av);
      fc.spawn_args = saved;
      if (!args_ok)
	return error_value ();
      ret = ft->ret;
      fnaddr = fval.t;
    }
  /* What the thread gets by reference has to outlive the function that
     starts it, which may return first.  A temporary of that function, such
     as the header of a view of an array or a receiver that no variable
     holds, is copied to the heap, which is the same for a value that
     nothing else reads.  A variable of it is kept on the heap by the
     analysis of what threads refer to; one that is not would be a mistake
     of that analysis, which is refused rather than left to the thread.  */
  for (unsigned i = 0; i < vec_safe_length (av); i++)
    {
      tree x = (*av)[i];
      STRIP_NOPS (x);
      if (TREE_CODE (x) != ADDR_EXPR)
	continue;
      tree obj = TREE_OPERAND (x, 0);
      tree base = get_base_address (obj);
      if (!base || !VAR_P (base) || is_global_var (base)
	  || DECL_CONTEXT (base) != fc.fndecl)
	continue;
      if (!DECL_ARTIFICIAL (base))
	{
	  error_at (c->loc, "a thread would refer to %qs in the frame of the "
		    "function that starts it, which may return first",
		    DECL_NAME (base) ? IDENTIFIER_POINTER (DECL_NAME (base))
				     : "a value");
	  return error_value ();
	}
      tree ot = TREE_TYPE (obj);
      tree pt = build_pointer_type (ot);
      tree p = fc.tmp (pt);
      fc.add (build2 (MODIFY_EXPR, pt, p,
		      fold_convert (pt, build_alloc (TYPE_SIZE_UNIT (ot),
						     false, ot))));
      fc.add (build2 (MODIFY_EXPR, ot, build_simple_mem_ref (p), obj));
      (*av)[i] = fold_convert (TREE_TYPE ((*av)[i]), p);
    }
  /* The context block: { void *th; ret res; fn; args... }  */
  tree ctx_t = make_node (RECORD_TYPE);
  std::vector<tree> fields;
  auto add_field = [&] (const char *nm, tree type) {
    tree fd = build_decl (UNKNOWN_LOCATION, FIELD_DECL,
			  nm ? get_identifier (nm) : NULL_TREE, type);
    DECL_CONTEXT (fd) = ctx_t;
    fields.push_back (fd);
    return fd;
  };
  tree f_th = add_field ("th", ptr_type_node);
  tree f_res = ret->kind != TK_VOID ? add_field ("res", gcc_type (ret))
				    : NULL_TREE;
  tree f_fn = add_field ("fn", TREE_TYPE (fnaddr));
  std::vector<tree> arg_fields;
  for (unsigned i = 0; i < vec_safe_length (av); i++)
    {
      char nm[32];
      snprintf (nm, sizeof nm, "a%u", i);
      arg_fields.push_back (add_field (nm, TREE_TYPE ((*av)[i])));
    }
  for (size_t i = 0; i + 1 < fields.size (); i++)
    DECL_CHAIN (fields[i]) = fields[i + 1];
  TYPE_FIELDS (ctx_t) = fields[0];
  layout_type (ctx_t);
  tree cpt = build_pointer_type (ctx_t);
  tree ctx = fc.tmp (cpt);
  fc.add (build2 (MODIFY_EXPR, cpt, ctx,
		  fold_convert (cpt, build_alloc (TYPE_SIZE_UNIT (ctx_t)))));
  tree cref = build_simple_mem_ref (ctx);
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (f_fn),
		  build3 (COMPONENT_REF, TREE_TYPE (f_fn), cref, f_fn,
			  NULL_TREE), fnaddr));
  for (unsigned i = 0; i < vec_safe_length (av); i++)
    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (arg_fields[i]),
		    build3 (COMPONENT_REF, TREE_TYPE (arg_fields[i]), cref,
			    arg_fields[i], NULL_TREE), (*av)[i]));
  /* The wrapper.  */
  static int counter;
  tree wtype = build_function_type_list (void_type_node, ptr_type_node,
					 NULL_TREE);
  tree wrapper = new_function ("__v_spawn_wrapper_" + std::to_string
			       (++counter), wtype, false, false);
  /* As V's documentation has it, a thread whose handle is discarded releases
     what its function returns.  */
  tree release = e->discarded && f_res && needs_drop (ret) ? drop_fn (ret)
		 : NULL_TREE;
  /* Of a closure, only if nothing else has it, unlike the official
     compiler, which releases any.  */
  bool release_res = e->discarded && f_res && unalias (ret)->kind == TK_FN
		     && exclusive_closure_fn_p (f);
  queue_job ([=] () {
    current_function_decl = wrapper;
    allocate_struct_function (wrapper, false);
    tree p = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("ctx"),
			 ptr_type_node);
    DECL_ARG_TYPE (p) = ptr_type_node;
    DECL_CONTEXT (p) = wrapper;
    DECL_ARGUMENTS (wrapper) = p;
    tree cr = build_simple_mem_ref (fold_convert (cpt, p));
    vec<tree, va_gc> *wargs = NULL;
    for (tree af : arg_fields)
      vec_safe_push (wargs, build3 (COMPONENT_REF, TREE_TYPE (af), cr, af,
				    NULL_TREE));
    tree fnv = build3 (COMPONENT_REF, TREE_TYPE (f_fn), cr, f_fn, NULL_TREE);
    tree call = build_call_vec_v (fnv, wargs);
    tree body = alloc_stmt_list ();
    if (f_res)
      append_to_statement_list_force
	(build2 (MODIFY_EXPR, TREE_TYPE (f_res),
		 build3 (COMPONENT_REF, TREE_TYPE (f_res), cr, f_res,
			 NULL_TREE), call), &body);
    else
      append_to_statement_list_force (call, &body);
    if (release)
      append_to_statement_list_force
	(build_call_expr (release, 1,
			  fold_convert (ptr_type_node, build_fold_addr_expr
					  (build3 (COMPONENT_REF,
						   TREE_TYPE (f_res), cr,
						   f_res, NULL_TREE)))),
	 &body);
    if (release_callee)
      append_to_statement_list_force
	(build_call_n (rt ("__v_closure_release"), 1,
		       fold_convert (ptr_type_node,
				     build3 (COMPONENT_REF, TREE_TYPE (f_fn),
					     cr, f_fn, NULL_TREE))), &body);
    if (release_res)
      append_to_statement_list_force
	(build_call_n (rt ("__v_closure_release"), 1,
		       fold_convert (ptr_type_node,
				     build3 (COMPONENT_REF, TREE_TYPE (f_res),
					     cr, f_res, NULL_TREE))), &body);
    std::vector<tree> vars;
    finish_function (wrapper, body, vars);
  });
  fc.add (build2 (MODIFY_EXPR, ptr_type_node,
		  build3 (COMPONENT_REF, ptr_type_node, cref, f_th, NULL_TREE),
		  build_call_n (rt ("__v_thread_spawn"), 2,
				build_fold_addr_expr (wrapper),
				fold_convert (ptr_type_node, ctx))));
  return Value (fold_convert (ptr_type_node, ctx), thread_of (ret));
}

} // namespace vfe
