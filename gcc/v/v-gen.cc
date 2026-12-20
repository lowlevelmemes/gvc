/* v-gen.cc -- Compiler generated helpers of the V front end: type
   descriptors, interface method tables, string conversion and equality
   functions, and closure trampolines.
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
#include "function.h"
#include "varasm.h"
#include "builtins.h"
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

/* A public, one-only (COMDAT) read-only variable.  */

tree
comdat_var (const std::string &name, tree type)
{
  tree v = build_decl (UNKNOWN_LOCATION, VAR_DECL,
		       get_identifier (name.c_str ()), type);
  TREE_PUBLIC (v) = 1;
  TREE_STATIC (v) = 1;
  TREE_READONLY (v) = 1;
  TREE_USED (v) = 1;
  DECL_ARTIFICIAL (v) = 1;
  DECL_CONTEXT (v) = translation_unit_decl ();
  DECL_COMDAT (v) = 1;
  make_decl_one_only (v, DECL_ASSEMBLER_NAME (v));
  return v;
}

static tree
build_record (const char *name, const std::vector<std::pair<const char *,
							     tree> > &fs)
{
  tree rec = make_node (RECORD_TYPE);
  tree chain = NULL_TREE;
  for (auto it = fs.rbegin (); it != fs.rend (); ++it)
    {
      tree f = build_decl (BUILTINS_LOCATION, FIELD_DECL,
			   get_identifier (it->first), it->second);
      DECL_CONTEXT (f) = rec;
      DECL_CHAIN (f) = chain;
      chain = f;
    }
  TYPE_FIELDS (rec) = chain;
  if (name)
    {
      tree td = build_decl (BUILTINS_LOCATION, TYPE_DECL,
			    get_identifier (name), rec);
      TYPE_NAME (rec) = td;
      TYPE_STUB_DECL (rec) = td;
      DECL_ARTIFICIAL (td) = 1;
    }
  layout_type (rec);
  return rec;
}

/* ---------------------------------------------------------------------
   Type descriptors.  The layout must match v_typeinfo in libv.  */

static tree
method_entry_type ()
{
  static tree t;
  if (!t)
    t = build_record ("__v_method_entry",
		      { { "name", gcc_string_type () },
			{ "fn", ptr_type_node },
			{ "sig", ptr_type_node },
			{ "flags", v_int_type () },
			{ "known", ptr_type_node } });
  return t;
}

static tree
field_entry_type ()
{
  static tree t;
  if (!t)
    t = build_record ("__v_field_entry",
		      { { "name", gcc_string_type () },
			{ "offset", v_int_type () },
			{ "sig", ptr_type_node },
			{ "flags", v_int_type () },
			{ "known", ptr_type_node } });
  return t;
}

static tree
typeinfo_type ()
{
  static tree t;
  if (!t)
    t = build_record ("__v_typeinfo",
		      { { "name", gcc_string_type () },
			{ "size", v_int_type () },
			{ "nmethods", v_int_type () },
			{ "methods", build_pointer_type (method_entry_type ()) },
			{ "nfields", v_int_type () },
			{ "fields", build_pointer_type (field_entry_type ()) },
			{ "is_iface", v_int_type () },
			{ "str", ptr_type_node },
			{ "qname", gcc_string_type () },
			{ "eq", ptr_type_node },
			{ "base", ptr_type_node },
			{ "module", ptr_type_node } });
  return t;
}

/* T without the aliases in it and in the elements of its arrays: `[]int`
   for `[]Number`, as the official compiler takes an interface holding
   either to hold the other.  */

VType *
deep_unalias (VType *t)
{
  VType *u = unalias (t);
  if (!u || !u->elem)
    return u;
  switch (u->kind)
    {
    case TK_ARRAY:
      return u->elem->kind == TK_VOID ? u : array_of (deep_unalias (u->elem));
    case TK_FIXED:
      return fixed_of (deep_unalias (u->elem), u->len);
    default:
      return u;
    }
}

/* The type information of the type that TI, the type information of an
   alias, names; TI itself for other types.  */

tree
typeinfo_base (tree ti)
{
  tree p = fold_convert (build_pointer_type (typeinfo_type ()), ti);
  return component (build_simple_mem_ref (p), "base");
}

static std::map<VType *, tree> typeinfos;
static std::map<std::string, tree> thunks;

/* A thunk calling method F of concrete type C with `void *self`, for the
   method table of interface IFACE, or with DYN, for the method tables
   made at run time.  The arguments of the parameters of F of another
   interface than the method of IFACE declares, which implements it, and
   with DYN of any interface, are converted to it.  */

static tree
method_thunk (VType *c, FnInfo *f, const std::vector<std::string> &path,
	      VType *iface = nullptr, bool dyn = false)
{
  resolve_fn (f);
  std::string name = "__v_thunk_" + type_symbol (c) + "." + f->symbol;
  const IfaceMethod *im = nullptr;
  if (iface && unalias (iface)->iface)
    for (auto &m : unalias (iface)->iface->methods)
      if (m.name == f->name)
	im = &m;
  std::vector<bool> conv (f->params.size (), false);
  bool any = false;
  for (size_t i = 0; i < f->params.size (); i++)
    {
      if (f->param_mut[i] || unalias (f->params[i])->kind != TK_IFACE)
	continue;
      conv[i] = dyn || (im && i < im->params.size ()
			&& unalias (im->params[i]) != unalias (f->params[i]));
      any |= conv[i];
    }
  if (any)
    name += dyn ? ".dyn" : "." + type_symbol (unalias (iface));
  auto it = thunks.find (name);
  if (it != thunks.end ())
    return it->second;
  std::vector<tree> pts;
  pts.push_back (ptr_type_node);
  for (size_t i = 0; i < f->params.size (); i++)
    {
      tree pt = gcc_type (f->params[i]);
      if (f->param_mut[i])
	pt = build_pointer_type (pt);
      pts.push_back (pt);
    }
  tree args = NULL_TREE;
  for (size_t i = pts.size (); i-- > 0;)
    args = tree_cons (NULL_TREE, pts[i], args);
  tree ft = build_function_type (gcc_type (f->ret),
				 chainon (args, void_list_node));
  tree decl = new_function (name, ft, true);
  thunks[name] = decl;
  queue_job ([=] () {
    current_function_decl = decl;
    allocate_struct_function (decl, false);
    tree parms = NULL_TREE;
    tree *pp = &parms;
    std::vector<tree> pds;
    for (size_t i = 0; i < pts.size (); i++)
      {
	tree p = build_decl (UNKNOWN_LOCATION, PARM_DECL, NULL_TREE, pts[i]);
	DECL_ARG_TYPE (p) = pts[i];
	DECL_CONTEXT (p) = decl;
	*pp = p;
	pp = &DECL_CHAIN (p);
	pds.push_back (p);
      }
    DECL_ARGUMENTS (decl) = parms;
    FnCtx fc;
    fc.fndecl = decl;
    fc.mod = f->mod;
    fc.push_scope ();
    fc.push_stmts ();
    /* An alias of a reference holds what it refers to.  */
    VType *oc = c->kind == TK_ALIAS && unalias (c)->kind == TK_PTR
		? unalias (c)->elem : c;
    Value self (build_simple_mem_ref (fold_convert
				      (build_pointer_type (gcc_type (oc)),
				       pds[0])), oc);
    self.lvalue = true;
    self.is_mut = true;
    for (auto &p : path)
      self = field_access (fc, self, p, UNKNOWN_LOCATION);
    vec<tree, va_gc> *av = NULL;
    VType *rt_ = f->recv;
    if (f->recv_ptr)
      vec_safe_push (av, fold_convert (build_pointer_type (gcc_type (rt_)),
				       addr_of (fc, self)));
    else if (unalias (rt_)->kind == TK_PTR)
      /* A receiver of an alias of a reference.  */
      vec_safe_push (av, fold_convert (gcc_type (rt_), addr_of (fc, self)));
    else
      {
	tree s = self.t;
	if (TYPE_MAIN_VARIANT (TREE_TYPE (s))
	    != TYPE_MAIN_VARIANT (gcc_type (rt_)))
	  s = fold_build1 (VIEW_CONVERT_EXPR, gcc_type (rt_), s);
	vec_safe_push (av, s);
      }
    for (size_t i = 1; i < pds.size (); i++)
      vec_safe_push (av, conv[i - 1]
			 ? recast_iface (fc, pds[i], f->params[i - 1])
			 : pds[i]);
    tree call = build_call_vec_v (get_fn_decl (f), av);
    if (f->ret->kind == TK_VOID)
      fc.add (call);
    else
      fc.add (build_return (fc, call));
    tree body = fc.pop_stmts ();
    finish_function (decl, body, fc.vars);
  });
  return decl;
}

/* A thunk for the method table: the str() that type C has when it does
   not declare one, as V's string conversion of a C.  */

static tree
auto_str_thunk (VType *c)
{
  std::string name = "__v_autostr_" + type_symbol (c);
  auto it = thunks.find (name);
  if (it != thunks.end ())
    return it->second;
  tree ft = build_function_type_list (gcc_string_type (), ptr_type_node,
				      NULL_TREE);
  tree decl = new_function (name, ft, true);
  thunks[name] = decl;
  queue_job ([=] () {
    current_function_decl = decl;
    allocate_struct_function (decl, false);
    tree p = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("obj"),
			 ptr_type_node);
    DECL_ARG_TYPE (p) = ptr_type_node;
    DECL_CONTEXT (p) = decl;
    DECL_ARGUMENTS (decl) = p;
    FnCtx fc;
    fc.fndecl = decl;
    fc.push_scope ();
    fc.push_stmts ();
    Value v (build_simple_mem_ref (fold_convert
				   (build_pointer_type (gcc_type (c)), p)), c);
    v.lvalue = true;
    VType *u = unalias (c);
    Value s = flag_v_issue_compatible
	      && (u->kind == TK_STRUCT || u->kind == TK_ARRAY
		  || u->kind == TK_MAP || u->kind == TK_SUM
		  || u->kind == TK_FIXED)
	      ? Value (build_call_n (str_fn_decl (c, true), 2, v.t,
				     integer_zero_node), bt.string)
	      : to_string (fc, v, UNKNOWN_LOCATION, false, 0);
    if (s.ok ())
      fc.add (build_return (fc, s.t));
    tree body = fc.pop_stmts ();
    finish_function (decl, body, fc.vars);
  });
  return decl;
}

/* All methods of T (including promoted ones), for the method table.  */

static void
collect_methods (VType *t, std::vector<std::pair<FnInfo *,
						 std::vector<std::string> > >
		 &out, std::set<std::string> &seen,
		 std::vector<std::string> path)
{
  for (VType *cur = t; cur; cur = cur->kind == TK_ALIAS ? cur->elem : nullptr)
    {
      for (auto &kv : cur->methods)
	{
	  if (kv.first.compare (0, 7, "static:") == 0)
	    continue;
	  FnInfo *f = kv.second;
	  if (f->is_generic && !f->generic_of)
	    continue;
	  if (!f->decl || f->decl->is_operator)
	    continue;
	  if (seen.count (kv.first))
	    continue;
	  seen.insert (kv.first);
	  out.push_back (std::make_pair (f, path));
	}
      if (cur->generic_of)
	for (auto &kv : cur->generic_of->methods)
	  {
	    if (kv.first.compare (0, 7, "static:") == 0 || seen.count (kv.first))
	      continue;
	    FnInfo *f = find_method (cur, kv.first, nullptr);
	    if (!f || (f->is_generic && !f->generic_of) || !f->decl
		|| f->decl->is_operator)
	      continue;
	    seen.insert (kv.first);
	    out.push_back (std::make_pair (f, path));
	  }
    }
  VType *u = unalias (t);
  if (u->kind == TK_STRUCT)
    {
      resolve_struct (u);
      for (auto &fi : u->st->fields)
	if (fi.is_embed)
	  {
	    std::vector<std::string> p2 = path;
	    p2.push_back (fi.name);
	    collect_methods (fi.type, out, seen, p2);
	  }
    }
}

static tree
string_entry (const std::string &s)
{
  return build_v_string (s);
}

/* The text that tells type T from others in the signatures that run-time
   checks of interfaces compare: equal for the types that same_type has the
   same.  */

static std::string
sig_text (VType *t)
{
  VType *u = unalias (t);
  switch (u->kind)
    {
    case TK_OPTION:
    case TK_RESULT:
      return (u->kind == TK_OPTION ? "?" : "!")
	     + (u->elem ? sig_text (u->elem) : std::string ());
    case TK_PTR:
      return "&" + type_identity (u->elem);
    case TK_FN:
      {
	std::string s = "fn(";
	for (size_t i = 0; i < u->params.size (); i++)
	  s += (u->param_mut[i] ? "&" + type_identity (u->params[i])
		: sig_text (u->params[i])) + ",";
	return s + (u->variadic ? "...)" : ")")
	       + (u->ret ? sig_text (u->ret) : std::string ());
      }
    default:
      return type_identity (u);
    }
}

/* That of a method with parameters PS, passed by reference where MUTS says
   so, and the result RET, as a pointer to its text; null if it depends on
   type parameters.  Arguments of interfaces are converted to the interface
   that the method takes.  In one of an interface, for IFACE, `*' stands for
   what same_params lets be `mut` or a reference.  */

static tree
method_sig (const std::vector<VType *> &ps, const std::vector<bool> &muts,
	    VType *ret, bool iface)
{
  std::string s = "(";
  for (size_t i = 0; i < ps.size (); i++)
    {
      if (type_has_generic (ps[i]))
	return null_pointer_node;
      bool m = i < muts.size () && muts[i];
      std::string p = !m && unalias (ps[i])->kind == TK_IFACE
		      ? std::string ("interface") : sig_text (ps[i]);
      if (m)
	p = (iface ? "*" : "mut ") + p;
      else if (iface && flag_v_issue_compatible && p[0] == '&')
	p[0] = '*';
      s += p + ",";
    }
  if (ret && type_has_generic (ret))
    return null_pointer_node;
  s += ")" + (ret ? sig_text (ret) : std::string ());
  return fold_convert (ptr_type_node,
		       build_string_literal (s.size () + 1, s.c_str ()));
}

static tree
field_sig (VType *t)
{
  if (type_has_generic (t))
    return null_pointer_node;
  std::string s = sig_text (t);
  return fold_convert (ptr_type_node,
		       build_string_literal (s.size () + 1, s.c_str ()));
}

/* For what the module M keeps private, the modules whose interfaces it may
   implement, as a C string; null for what is PUB.  */

static tree
known_modules (Module *m, bool pub)
{
  if (pub || !m)
    return null_pointer_node;
  std::string s = modules_known_to (m);
  return fold_convert (ptr_type_node,
		       build_string_literal (s.size () + 1, s.c_str ()));
}

/* An entry of the methods of a type descriptor.  */

static tree
method_entry (const std::string &name, tree fn, tree sig, int flags,
	      tree known)
{
  tree t = method_entry_type ();
  tree f = TYPE_FIELDS (t);
  vec<constructor_elt, va_gc> *ee = NULL;
  CONSTRUCTOR_APPEND_ELT (ee, f, string_entry (name));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ee, f, fn);
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ee, f, sig);
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ee, f, isize_cst (flags));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ee, f, known);
  return build_constructor (t, ee);
}

/* And one of its fields.  */

static tree
field_entry (const std::string &name, tree offset, tree sig, int flags,
	     tree known)
{
  tree t = field_entry_type ();
  tree f = TYPE_FIELDS (t);
  vec<constructor_elt, va_gc> *ee = NULL;
  CONSTRUCTOR_APPEND_ELT (ee, f, string_entry (name));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ee, f, offset);
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ee, f, sig);
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ee, f, isize_cst (flags));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ee, f, known);
  return build_constructor (t, ee);
}

tree
typeinfo_decl (VType *t)
{
  auto it = typeinfos.find (t);
  if (it != typeinfos.end ())
    return it->second;
  tree ti_t = typeinfo_type ();
  std::string name = "__v_typeinfo_" + type_symbol (t);
  /* An interface's method that needs a `mut` receiver does not when
     issue-compatible, which other modules may be compiled without.  */
  if (flag_v_issue_compatible && unalias (t)->kind == TK_IFACE)
    name += ".strict";
  tree var = comdat_var (name, ti_t);
  typeinfos[t] = var;
  VType *u = unalias (t);
  bool is_iface = u->kind == TK_IFACE;
  /* Methods.  */
  tree methods = null_pointer_node;
  long long nm = 0;
  tree fields = null_pointer_node;
  long long nf = 0;
  if (is_iface)
    {
      resolve_iface (u);
      if (!u->iface->methods.empty ())
	{
	  tree at = build_array_type_nelts (method_entry_type (),
					    u->iface->methods.size ());
	  vec<constructor_elt, va_gc> *ce = NULL;
	  for (size_t i = 0; i < u->iface->methods.size (); i++)
	    {
	      const IfaceMethod &im = u->iface->methods[i];
	      int flags = (im.is_mut && !flag_v_issue_compatible ? 1 : 0)
			  | (im.is_unsafe ? 2 : 0) | (im.is_mut ? 4 : 0);
	      CONSTRUCTOR_APPEND_ELT (ce, size_int (i),
				      method_entry (im.name, null_pointer_node,
						    method_sig (im.params,
								im.param_mut,
								im.ret, true),
						    flags, null_pointer_node));
	    }
	  tree arr = comdat_var (name + ".methods", at);
	  DECL_INITIAL (arr) = build_constructor (at, ce);
	  add_global_decl (arr);
	  methods = build_fold_addr_expr (arr);
	  nm = u->iface->methods.size ();
	}
      if (!u->iface->fields.empty ())
	{
	  tree at = build_array_type_nelts (field_entry_type (),
					    u->iface->fields.size ());
	  vec<constructor_elt, va_gc> *ce = NULL;
	  for (size_t i = 0; i < u->iface->fields.size (); i++)
	    {
	      const FieldInfo &fi = u->iface->fields[i];
	      CONSTRUCTOR_APPEND_ELT (ce, size_int (i),
				      field_entry (fi.name, isize_cst (0),
						   field_sig (fi.type),
						   fi.is_mut,
						   null_pointer_node));
	    }
	  tree arr = comdat_var (name + ".fields", at);
	  DECL_INITIAL (arr) = build_constructor (at, ce);
	  add_global_decl (arr);
	  fields = build_fold_addr_expr (arr);
	  nf = u->iface->fields.size ();
	}
    }
  else
    {
      std::vector<std::pair<FnInfo *, std::vector<std::string> > > ms;
      std::set<std::string> seen;
      collect_methods (t, ms, seen, std::vector<std::string> ());
      /* Those that take a shared value are no methods of an interface, nor
	 are those of what a union holds.  */
      for (size_t i = ms.size (); i-- > 0;)
	if (takes_shared_p (ms[i].first->decl)
	    || (!flag_v_issue_compatible
		&& embedded_in_union_p (t, ms[i].second)))
	  ms.erase (ms.begin () + i);
      if (!ms.empty ())
	{
	  tree at = build_array_type_nelts (method_entry_type (), ms.size ());
	  vec<constructor_elt, va_gc> *ce = NULL;
	  for (size_t i = 0; i < ms.size (); i++)
	    {
	      FnInfo *f = ms[i].first;
	      tree th = method_thunk (t, f, ms[i].second, nullptr, true);
	      FnDecl *fd = f->decl ? f->decl
			   : f->generic_of ? f->generic_of->decl : nullptr;
	      int flags = (f->recv_mut || f->recv_ptr ? 1 : 0)
			  | (fd && find_attr (fd->attrs, "unsafe") ? 2 : 0)
			  | (f->recv_mut ? 4 : 0);
	      CONSTRUCTOR_APPEND_ELT (ce, size_int (i),
				      method_entry (f->name,
						    fold_convert
						      (ptr_type_node,
						       build_fold_addr_expr
							 (th)),
						    method_sig (f->params,
								f->param_mut,
								f->ret, false),
						    flags,
						    known_modules
						      (f->mod,
						       !fd || fd->is_pub)));
	    }
	  tree arr = comdat_var (name + ".methods", at);
	  DECL_INITIAL (arr) = build_constructor (at, ce);
	  add_global_decl (arr);
	  methods = build_fold_addr_expr (arr);
	  nm = ms.size ();
	}
      if (u->kind == TK_STRUCT)
	{
	  resolve_struct (u);
	  complete_struct (u);
	  /* Its fields and, for the interfaces that casts look up at run
	     time, those of the structs embedded in it, which its own
	     fields hide; without those of unions, which only unsafe code
	     reads.  */
	  std::vector<tree> fl;
	  std::set<std::string> seen;
	  std::function<void (VType *, tree, int, bool)> add
	    = [&] (VType *st, tree base, int depth, bool overlaid) {
		overlaid |= st->st->is_union && !st->is_c
			    && !flag_v_issue_compatible;
		for (auto &fi : st->st->fields)
		  if (seen.insert (fi.name).second && !overlaid)
		    fl.push_back (field_entry
				    (fi.name,
				     fold_convert (v_int_type (),
						   size_binop
						     (PLUS_EXPR, base,
						      byte_position
							(fi.field))),
				     field_sig (fi.type),
				     fi.is_mut || fi.is_global,
				     known_modules (st->mod,
						    fi.is_pub || fi.is_global
						    || st->is_c
						    || st->in_c_struct)));
		for (auto &fi : st->st->fields)
		  {
		    VType *et = unalias (fi.type);
		    if (fi.is_embed && et->kind == TK_STRUCT && depth < 8)
		      {
			resolve_struct (et);
			complete_struct (et);
			add (et, size_binop (PLUS_EXPR, base,
					     byte_position (fi.field)),
			     depth + 1, overlaid);
		      }
		  }
	      };
	  add (u, size_zero_node, 0, false);
	  if (!fl.empty ())
	    {
	      tree at = build_array_type_nelts (field_entry_type (),
						fl.size ());
	      vec<constructor_elt, va_gc> *ce = NULL;
	      for (size_t i = 0; i < fl.size (); i++)
		CONSTRUCTOR_APPEND_ELT (ce, size_int (i), fl[i]);
	      tree arr = comdat_var (name + ".fields", at);
	      DECL_INITIAL (arr) = build_constructor (at, ce);
	      add_global_decl (arr);
	      fields = build_fold_addr_expr (arr);
	      nf = fl.size ();
	    }
	}
    }
  /* A string conversion thunk: string (*) (void *obj, int indent).  */
  tree strfn = null_pointer_node;
  if (!is_iface && u->kind != TK_VOID)
    {
      std::string sname = "__v_strthunk_" + type_symbol (t);
      tree ft = build_function_type_list (gcc_string_type (), ptr_type_node,
					  integer_type_node, NULL_TREE);
      tree d = new_function (sname, ft, true);
      VType *tt = t;
      queue_job ([=] () {
	current_function_decl = d;
	allocate_struct_function (d, false);
	tree p = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			     get_identifier ("obj"), ptr_type_node);
	DECL_ARG_TYPE (p) = ptr_type_node;
	DECL_CONTEXT (p) = d;
	tree pi = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			      get_identifier ("indent"), integer_type_node);
	DECL_ARG_TYPE (pi) = integer_type_node;
	DECL_CONTEXT (pi) = d;
	DECL_CHAIN (p) = pi;
	DECL_ARGUMENTS (d) = p;
	FnCtx fc;
	fc.fndecl = d;
	fc.push_scope ();
	fc.push_stmts ();
	Value v (build_simple_mem_ref (fold_convert
				       (build_pointer_type (gcc_type (tt)), p)),
		 tt);
	v.lvalue = true;
	/* An aggregate is indented as the value that holds the interface
	   is.  */
	VType *uu = unalias (tt);
	FnInfo *custom;
	Value s;
	bool has_custom = has_custom_str (tt, &custom);
	FnDecl *cd = has_custom && custom ? custom->decl : nullptr;
	if (has_custom && cd && find_attr (cd->attrs, "unsafe"))
	  /* As V's documentation has it, the formatting of an interface
	     value skips an @[unsafe] str() of what it holds, which prints
	     as an empty value of its type, as with the official
	     compiler.  */
	  s = Value (build_v_string (tt->name + "{}"), bt.string);
	else if (!has_custom
		 && (uu->kind == TK_STRUCT || uu->kind == TK_ARRAY
		     || uu->kind == TK_MAP || uu->kind == TK_SUM
		     || uu->kind == TK_FIXED))
	  s = Value (build_call_n (str_fn_decl (tt), 2, v.t, pi), bt.string);
	else
	  s = to_string (fc, v, UNKNOWN_LOCATION, true, 0);
	if (s.ok ())
	  fc.add (build_return (fc, s.t));
	tree body = fc.pop_stmts ();
	finish_function (d, body, fc.vars);
      });
      strfn = fold_convert (ptr_type_node, build_fold_addr_expr (d));
    }
  /* An equality thunk: bool (*) (void *a, void *b), through which two
     interface values that hold this type compare what they hold, as with
     the official compiler.  */
  tree eqfn = null_pointer_node;
  switch (is_iface ? TK_VOID : u->kind)
    {
    case TK_INT: case TK_FLOAT: case TK_BOOL: case TK_STRING: case TK_ENUM:
    case TK_ARRAY: case TK_FIXED: case TK_MAP: case TK_SUM: case TK_PTR:
    case TK_VOIDPTR: case TK_OPTION:
    case TK_STRUCT:
      if (u->kind == TK_STRUCT && u->is_c)
	break;
      {
	std::string ename = "__v_eqthunk_" + type_symbol (t);
	tree ft = build_function_type_list (boolean_type_node, ptr_type_node,
					    ptr_type_node, NULL_TREE);
	tree d = new_function (ename, ft, true);
	VType *tt = t;
	queue_job ([=] () {
	  current_function_decl = d;
	  allocate_struct_function (d, false);
	  tree pa = build_decl (UNKNOWN_LOCATION, PARM_DECL,
				get_identifier ("a"), ptr_type_node);
	  tree pb = build_decl (UNKNOWN_LOCATION, PARM_DECL,
				get_identifier ("b"), ptr_type_node);
	  DECL_ARG_TYPE (pa) = ptr_type_node;
	  DECL_ARG_TYPE (pb) = ptr_type_node;
	  DECL_CONTEXT (pa) = d;
	  DECL_CONTEXT (pb) = d;
	  DECL_CHAIN (pa) = pb;
	  DECL_ARGUMENTS (d) = pa;
	  FnCtx fc;
	  fc.fndecl = d;
	  fc.push_scope ();
	  fc.push_stmts ();
	  tree pt = build_pointer_type (gcc_type (tt));
	  Value x (build_simple_mem_ref (fold_convert (pt, pa)), tt);
	  Value y (build_simple_mem_ref (fold_convert (pt, pb)), tt);
	  x.lvalue = y.lvalue = true;
	  /* A type that cannot be compared holds values that are never
	     equal.  */
	  diagnostics::buffer quiet (*global_dc);
	  diagnostics::buffer *saved = global_dc->get_diagnostic_buffer ();
	  global_dc->set_diagnostic_buffer (&quiet);
	  Value e = build_eq (fc, x, y, UNKNOWN_LOCATION, false);
	  global_dc->clear_diagnostic_buffer (quiet);
	  global_dc->set_diagnostic_buffer (saved);
	  fc.add (build_return (fc, e.ok () ? e.t : boolean_false_node));
	  tree body = fc.pop_stmts ();
	  finish_function (d, body, fc.vars);
	});
	eqfn = fold_convert (ptr_type_node, build_fold_addr_expr (d));
      }
      break;
    default:
      break;
    }
  tree gt = gcc_type (t);
  tree size = gt == void_type_node || !TYPE_SIZE_UNIT (gt) ? size_zero_node
	      : TYPE_SIZE_UNIT (gt);
  vec<constructor_elt, va_gc> *ce = NULL;
  tree f = TYPE_FIELDS (ti_t);
  CONSTRUCTOR_APPEND_ELT (ce, f, string_entry (t->name));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ce, f, fold_convert (v_int_type (), size));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ce, f, isize_cst (nm));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ce, f, fold_convert (TREE_TYPE (f), methods));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ce, f, isize_cst (nf));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ce, f, fold_convert (TREE_TYPE (f), fields));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ce, f, isize_cst (is_iface));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ce, f, strfn);
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ce, f, string_entry (qualified_type_name (t)));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (ce, f, eqfn);
  /* The type information of the type that an alias names, or of the
     type without the aliases in it, which an interface holding a value
     of either matches; that of the type itself for others.  */
  f = DECL_CHAIN (f);
  VType *du = deep_unalias (t);
  tree base = du && du != t ? typeinfo_decl (du) : var;
  CONSTRUCTOR_APPEND_ELT (ce, f, fold_convert (ptr_type_node,
					       build_fold_addr_expr (base)));
  /* The module of an interface, which the private methods and fields of the
     types that a run-time test asks about have to know of; not for those of
     builtin, and not when issue-compatible.  */
  f = DECL_CHAIN (f);
  tree module = null_pointer_node;
  if (is_iface && u->mod && u->mod != comp.builtin && !flag_v_issue_compatible)
    {
      std::string s = "\n" + u->mod->path + "\n";
      module = fold_convert (ptr_type_node,
			     build_string_literal (s.size () + 1, s.c_str ()));
    }
  CONSTRUCTOR_APPEND_ELT (ce, f, module);
  DECL_INITIAL (var) = build_constructor (ti_t, ce);
  add_global_decl (var);
  return var;
}

/* ---------------------------------------------------------------------
   Interface method tables.  The layout matches the runtime: the type
   descriptor, then the methods, then the field offsets.  */

static std::map<VType *, tree> itab_types;

tree
itab_type (VType *iface)
{
  VType *u = unalias (iface);
  auto it = itab_types.find (u);
  if (it != itab_types.end ())
    return it->second;
  resolve_iface (u);
  size_t nm = u->iface->methods.size ();
  size_t nf = u->iface->fields.size ();
  tree t = build_record (nullptr,
			 { { "type", ptr_type_node },
			   { "methods", build_array_type_nelts
					  (ptr_type_node, nm ? nm : 1) },
			   { "offsets", build_array_type_nelts
					  (v_int_type (), nf ? nf : 1) } });
  itab_types[u] = t;
  return t;
}

tree
iface_method_slot (VType *iface, const std::string &name, int *index)
{
  VType *u = unalias (iface);
  resolve_iface (u);
  for (size_t i = 0; i < u->iface->methods.size (); i++)
    if (u->iface->methods[i].name == name)
      {
	*index = (int) i;
	return boolean_true_node;
      }
  for (size_t i = 0; i < u->iface->methods.size (); i++)
    if (plain_name (u->iface->methods[i].name) == plain_name (name))
      {
	*index = (int) i;
	return boolean_true_node;
      }
  *index = -1;
  return NULL_TREE;
}

int
iface_field_index (VType *iface, const std::string &name)
{
  VType *u = unalias (iface);
  resolve_iface (u);
  for (size_t i = 0; i < u->iface->fields.size (); i++)
    if (u->iface->fields[i].name == name)
      return (int) i;
  return -1;
}

static bool
find_field_offset (VType *t, const std::string &name, tree *off)
{
  VType *u = unalias (t);
  /* The fields of arrays and strings.  */
  if (u->kind == TK_ARRAY || u->kind == TK_STRING)
    for (tree f = TYPE_FIELDS (gcc_type (u)); f; f = DECL_CHAIN (f))
      if (TREE_CODE (f) == FIELD_DECL && DECL_NAME (f)
	  && name == IDENTIFIER_POINTER (DECL_NAME (f)))
	{
	  *off = byte_position (f);
	  return true;
	}
  if (u->kind != TK_STRUCT)
    return false;
  resolve_struct (u);
  complete_struct (u);
  for (auto &fi : u->st->fields)
    if (fi.name == name)
      {
	*off = byte_position (fi.field);
	return true;
      }
  for (auto &fi : u->st->fields)
    if (fi.is_embed && unalias (fi.type)->kind == TK_STRUCT)
      {
	tree sub;
	if (find_field_offset (fi.type, name, &sub))
	  {
	    *off = size_binop (PLUS_EXPR, byte_position (fi.field), sub);
	    return true;
	  }
      }
  return false;
}

/* The type information of what an interface that is made of a reference to a T
   holds, when issue-compatible: that of T, marked with a 2 in is_iface.  */

static tree
ref_typeinfo_decl (VType *t)
{
  static std::map<VType *, tree> known;
  tree &var = known[t];
  if (var)
    return var;
  tree plain = typeinfo_decl (t);
  tree ti_t = typeinfo_type ();
  var = comdat_var ("__v_typeinfo_" + type_symbol (t) + ".ref", ti_t);
  VType *du = deep_unalias (t);
  vec<constructor_elt, va_gc> *ce = NULL;
  for (auto &elt : *CONSTRUCTOR_ELTS (DECL_INITIAL (plain)))
    {
      tree v = elt.value;
      if (elt.index == find_field (ti_t, "is_iface"))
	v = isize_cst (2);
      else if (elt.index == find_field (ti_t, "base"))
	v = fold_convert (ptr_type_node,
			  build_fold_addr_expr (typeinfo_decl (du ? du : t)));
      CONSTRUCTOR_APPEND_ELT (ce, elt.index, v);
    }
  DECL_INITIAL (var) = build_constructor (ti_t, ce);
  add_global_decl (var);
  return var;
}

/* Whether ITAB is the method table of an interface made of a reference.  */

tree
itab_of_ref (tree itab)
{
  tree tpp = build_pointer_type (build_pointer_type (typeinfo_type ()));
  tree ti = build_simple_mem_ref (fold_convert (tpp, itab));
  return build2 (EQ_EXPR, boolean_type_node,
		 component (build_simple_mem_ref (ti), "is_iface"),
		 isize_cst (2));
}

static std::map<std::string, tree> itabs;

tree
itab_decl (VType *concrete, VType *iface, bool of_ref)
{
  VType *ui = unalias (iface);
  std::string name = "__v_itab_" + type_symbol (concrete) + "."
		     + type_symbol (ui) + (of_ref ? ".ref" : "");
  auto it = itabs.find (name);
  if (it != itabs.end ())
    return it->second;
  tree t = itab_type (ui);
  tree var = comdat_var (name, t);
  itabs[name] = var;
  resolve_iface (ui);
  /* An alias of a reference holds what it refers to.  */
  VType *held = concrete;
  if (concrete->kind == TK_ALIAS && unalias (concrete)->kind == TK_PTR)
    held = unalias (unalias (concrete)->elem);
  vec<constructor_elt, va_gc> *ce = NULL;
  tree f_type = TYPE_FIELDS (t);
  tree f_methods = DECL_CHAIN (f_type);
  tree f_offsets = DECL_CHAIN (f_methods);
  CONSTRUCTOR_APPEND_ELT (ce, f_type,
			  fold_convert (ptr_type_node,
					build_fold_addr_expr
					  (of_ref ? ref_typeinfo_decl (held)
					   : typeinfo_decl (held))));
  vec<constructor_elt, va_gc> *me = NULL;
  for (size_t i = 0; i < ui->iface->methods.size (); i++)
    {
      std::vector<std::string> path;
      FnInfo *f = find_method (concrete, ui->iface->methods[i].name, nullptr,
			       &path);
      tree v = null_pointer_node;
      if (f && f->is_generic && !f->generic_of)
	f = nullptr;
      if (f)
	v = fold_convert (ptr_type_node,
			  build_fold_addr_expr (method_thunk (concrete, f,
							      path, ui)));
      else if (ui->iface->methods[i].name == "str"
	       && ui->iface->methods[i].params.empty ()
	       && concrete->kind != TK_IFACE)
	v = fold_convert (ptr_type_node,
			  build_fold_addr_expr (auto_str_thunk (concrete)));
      CONSTRUCTOR_APPEND_ELT (me, size_int (i), v);
    }
  CONSTRUCTOR_APPEND_ELT (ce, f_methods,
			  build_constructor (TREE_TYPE (f_methods), me));
  vec<constructor_elt, va_gc> *oe = NULL;
  for (size_t i = 0; i < ui->iface->fields.size (); i++)
    {
      tree off = size_zero_node;
      find_field_offset (held, ui->iface->fields[i].name, &off);
      CONSTRUCTOR_APPEND_ELT (oe, size_int (i),
			      fold_convert (v_int_type (), off));
    }
  CONSTRUCTOR_APPEND_ELT (ce, f_offsets,
			  build_constructor (TREE_TYPE (f_offsets), oe));
  DECL_INITIAL (var) = build_constructor (t, ce);
  add_global_decl (var);
  return var;
}

/* ---------------------------------------------------------------------
   String conversion functions.  */

/* Builtin types print themselves; their str() methods in the builtin
   module are only for explicit calls.  */

static bool
prints_itself (VType *t)
{
  switch (t->kind)
    {
    case TK_STRING: case TK_INT: case TK_FLOAT: case TK_BOOL: case TK_ARRAY:
    case TK_MAP: case TK_FIXED: case TK_PTR: case TK_VOIDPTR:
    case TK_INT_LIT: case TK_FLOAT_LIT:
      return true;
    default:
      return false;
    }
}

/* The instance of F, the str[T]() of the alias T, that prints its values, as
   with the official compiler: that for the type that the elements or the type
   arguments of what T names are of, or int.  */

static FnInfo *
alias_str_instance (VType *t, FnInfo *f)
{
  VType *a = unalias (t);
  while (a && (a->kind == TK_ARRAY || a->kind == TK_FIXED
	       || (a->generic_of && !a->elems.empty ())))
    a = unalias (a->generic_of ? a->elems[0] : a->elem);
  if (!a || a == unalias (t) || type_has_generic (a))
    a = bt.int_;
  return instantiate_fn (f, std::vector<VType *> (f->generic_params.size (),
						   a), f->decl->loc);
}

/* The str() method that alias T, or an alias that T names, declares,
   if any.  */

static FnInfo *
alias_own_str (VType *t)
{
  for (VType *cur = t; cur && cur->kind == TK_ALIAS; cur = cur->elem)
    {
      auto it = cur->methods.find ("str");
      if (it == cur->methods.end ())
	continue;
      FnInfo *f = it->second;
      if (f->is_generic && !f->generic_of && f->decl && f->decl->body)
	f = alias_str_instance (cur, f);
      if (f && f->decl && f->decl->body)
	{
	  resolve_fn (f);
	  if (f->params.empty () && f->ret == bt.string)
	    return f;
	}
      return nullptr;
    }
  return nullptr;
}

/* As with the official V compiler, an alias of an aggregate prints as
   `Alias(value)`, and one of a number, a string, an enum, a pointer, an
   option or a function as its value.  */

static bool
alias_wraps (VType *t)
{
  if (!t || t->kind != TK_ALIAS)
    return false;
  switch (unalias (t)->kind)
    {
    case TK_STRUCT: case TK_ARRAY: case TK_FIXED: case TK_MAP: case TK_SUM:
    case TK_IFACE: case TK_CHAN: case TK_THREAD:
      return true;
    default:
      return false;
    }
}

/* Whether alias T is of a number, a string or a bool, which an option or a
   sum prints with the name of the alias.  */

static bool
alias_of_scalar (VType *t)
{
  if (!t || t->kind != TK_ALIAS)
    return false;
  switch (unalias (t)->kind)
    {
    case TK_STRING: case TK_INT: case TK_FLOAT: case TK_BOOL:
      return true;
    default:
      return false;
    }
}

/* NAME without the module that qualifies it.  */

static std::string
unqualified_name (const std::string &name)
{
  size_t end = name.find ('[');
  size_t dot = name.rfind ('.', end == std::string::npos ? end : end - 1);
  return dot == std::string::npos ? name : name.substr (dot + 1);
}

bool
has_custom_str (VType *t, FnInfo **out)
{
  if (!t)
    return false;
  /* A module can declare str() on an array or a map type of its own
     elements, as json2 does on []Any, which prints them.  */
  if (t->kind == TK_ARRAY || t->kind == TK_MAP || t->kind == TK_FIXED)
    {
      auto it = t->methods.find ("str");
      if (it != t->methods.end ())
	{
	  FnInfo *f = it->second;
	  if (f->decl && f->decl->body && f->mod && f->mod->name != "builtin")
	    {
	      resolve_fn (f);
	      if (f->params.empty () && f->ret == bt.string)
		{
		  *out = f;
		  return true;
		}
	    }
	}
    }
  if (prints_itself (t))
    return false;
  /* The str() method of what an aggregate alias names prints inside
     `Alias(...)`.  */
  bool wraps = alias_wraps (t);
  VType *cur = t;
  while (cur)
    {
      if (cur != t && cur->kind != TK_ALIAS
	  && (wraps || prints_itself (cur)))
	return false;
      auto it = cur->methods.find ("str");
      if (it != cur->methods.end ())
	{
	  FnInfo *f = it->second;
	  if (f->is_generic && !f->generic_of && cur->kind == TK_ALIAS
	      && f->decl && f->decl->body)
	    {
	      f = alias_str_instance (cur, f);
	      if (!f)
		return false;
	    }
	  if (f->decl && f->decl->body
	      && !(f->is_generic && !f->generic_of))
	    {
	      resolve_fn (f);
	      if (f->params.empty () && f->ret == bt.string)
		{
		  *out = f;
		  return true;
		}
	    }
	  return false;
	}
      if (cur->generic_of)
	{
	  FnInfo *f = find_method (cur, "str", nullptr);
	  if (f && f->decl && f->decl->body)
	    {
	      resolve_fn (f);
	      if (f->params.empty () && f->ret == bt.string)
		{
		  *out = f;
		  return true;
		}
	    }
	}
      if (cur->kind == TK_ALIAS)
	{
	  cur = cur->elem;
	  continue;
	}
      break;
    }
  return false;
}

static std::map<VType *, tree> str_fns;

/* The issue-compatible mode's str() of what an interface that declares
   it holds, for types without one, which prints as the official compiler
   has it do, unlike values elsewhere: without the names of aliases and
   interfaces, and without `&`.  */
static std::map<VType *, tree> boxed_str_fns;

/* The function that prints so what an interface holds.  */
static tree boxed_iface_fn;
static bool boxed_iface_emitted;

static tree
boxed_iface_str_decl ()
{
  if (!boxed_iface_fn)
    boxed_iface_fn
      = new_function ("__v_boxed_iface_str",
		      build_function_type_list (gcc_string_type (),
						ptr_type_node, ptr_type_node,
						integer_type_node, NULL_TREE),
		      false, false);
  return boxed_iface_fn;
}
static std::map<VType *, tree> eq_fns;
static std::map<VType *, tree> enum_fns;

static tree
cat (tree a, tree b)
{
  return build_call_n (rt ("__v_string_concat"), 2, a, b);
}

/* What stands for the reference P to a T among the references that are being
   printed.  The official compiler tells a struct from its first field,
   which has the same address, by the type.  */

tree
str_guard_key (tree p, VType *t)
{
  p = fold_convert (ptr_type_node, p);
  if (!flag_v_issue_compatible || POINTER_SIZE != 64)
    return p;
  unsigned HOST_WIDE_INT h = 0;
  for (char c : unalias (t)->cname)
    h = h * 31 + (unsigned char) c;
  h = (h & 0x7fff) << 48;
  tree it = long_long_unsigned_type_node;
  return fold_convert (ptr_type_node,
		       build2 (BIT_XOR_EXPR, it, fold_convert (it, p),
			       build_int_cstu (it, h)));
}

/* Emit a function body generator for a function DECL with parameters
   (T x, int indent) returning string.  */

static void
gen_str_body (tree decl, VType *t, bool boxed)
{
  bool strict = flag_v_issue_compatible;
  current_function_decl = decl;
  allocate_struct_function (decl, false);
  tree px = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("x"),
			gcc_type (t));
  DECL_ARG_TYPE (px) = gcc_type (t);
  DECL_CONTEXT (px) = decl;
  tree pi = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("indent"),
			integer_type_node);
  DECL_ARG_TYPE (pi) = integer_type_node;
  DECL_CONTEXT (pi) = decl;
  DECL_CHAIN (px) = pi;
  DECL_ARGUMENTS (decl) = px;
  FnCtx fc;
  fc.fndecl = decl;
  fc.push_scope ();
  fc.push_stmts ();
  VType *u = unalias (t);
  tree res = fc.make_var (gcc_string_type (), "res");
  auto set = [&] (tree v) {
    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, v));
  };
  auto append = [&] (tree v) { set (cat (res, v)); };
  /* Indentation strings: 4 spaces per level.  */
  tree ind1 = fc.make_var (gcc_string_type (), "ind1");
  tree ind0 = fc.make_var (gcc_string_type (), "ind0");
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (ind0), ind0,
		  build_call_n (rt ("__v_string_repeat"), 2,
				build_v_string ("    "),
				fold_convert (v_int_type (), pi))));
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (ind1), ind1,
		  cat (ind0, build_v_string ("    "))));
  tree next_ind = build2 (PLUS_EXPR, integer_type_node, pi, integer_one_node);
  /* Struct fields are indented one level deeper; the elements of
     arrays, maps, sums, options and tuples stay at their level.  */
  /* Like V: runes are quoted in arrays, maps and sums, but not as struct
     fields or option payloads.  */
  auto elem_str_at = [&] (Value v, tree ind, bool quote_rune = true,
			  bool quote_string = true) -> tree {
    VType *eu = unalias (v.type);
    /* A shared value prints as what it holds, as with the official
       compiler.  */
    if (eu->kind == TK_SHARED && eu->elem)
      {
	v = Value (component (build_simple_mem_ref (v.t), "val"), eu->elem);
	eu = unalias (v.type);
      }
    /* References inside other values print as `&` and what they refer
       to, or `&nil`.  */
    bool nested = eu->kind == TK_STRUCT || eu->kind == TK_ARRAY
		  || eu->kind == TK_MAP || eu->kind == TK_SUM
		  || eu->kind == TK_FIXED || eu->kind == TK_OPTION
		  || eu->kind == TK_PTR
		  || (eu->kind == TK_IFACE && eu != unalias (bt.ierror)
		      && !iface_declares_str (eu));
    FnInfo *custom;
    if (nested && !has_custom_str (v.type, &custom))
      {
	tree fn = str_fn_decl (v.type, boxed);
	return build_call_n (fn, 2, v.t, ind);
      }
    /* A voidptr inside another value is its address without 0x.  */
    if (eu->kind == TK_VOIDPTR)
      return build_call_n (rt ("__v_ptr_hex"), 1,
			   fold_convert (ptr_type_node, v.t));
    if (eu->kind == TK_CHAN)
      {
	/* chan int{ cap: 0, closed: false }, on lines of their own at the
	   indentation of IND.  */
	tree ch = save_to_tmp (fc, v.t);
	tree in0 = build_call_n (rt ("__v_string_repeat"), 2,
				 build_v_string ("    "),
				 fold_convert (v_int_type (), ind));
	tree in1 = cat (in0, build_v_string ("    "));
	tree cap = build_call_n (rt ("__v_i64_str"), 1,
				 fold_convert (gcc_type (bt.i64),
					       build_call_n (rt ("__v_chan_cap"),
							     1, ch)));
	tree closed = build_call_n (rt ("__v_bool_str"), 1,
				    build_call_n (rt ("__v_chan_closed"), 1,
						  ch));
	tree s = cat (build_v_string (eu->name + "{\n"), in1);
	s = cat (cat (cat (s, build_v_string ("cap: ")), cap),
		 build_v_string (", closed: "));
	return cat (cat (cat (cat (s, closed), build_v_string ("\n")), in0),
		    build_v_string ("}"));
      }
    bool q = eu->kind == TK_INT && eu->is_rune ? quote_rune || boxed
						 : quote_string;
    Value s = to_string (fc, v, UNKNOWN_LOCATION, q, 0);
    return s.ok () ? s.t : build_v_string ("?");
  };
  auto elem_str = [&] (Value v, bool deeper = false,
		       bool quote_rune = true) -> tree {
    return elem_str_at (v, deeper ? next_ind : pi, quote_rune);
  };
  /* The payload of an option, where, as with the official compiler, an
     interface that declares str() keeps its name: Option(Nested(x)).  */
  auto payload_str = [&] (Value v) -> tree {
    VType *pu = unalias (v.type);
    if (pu->kind == TK_IFACE && pu != unalias (bt.ierror)
	&& iface_declares_str (pu))
      return build_call_n (str_fn_decl (v.type, boxed), 2, v.t, pi);
    return elem_str (v, false, false);
  };
  /* Whether a field of type T of the struct that is printed is an array of
     the struct, at any depth, whose elements the official compiler takes
     for circular.  */
  auto array_of_itself = [&] (VType *ft) -> bool {
    bool array = false;
    for (ft = unalias (ft); ft && (ft->kind == TK_ARRAY
				   || ft->kind == TK_OPTION);
	 ft = ft->elem ? unalias (ft->elem) : nullptr)
      array |= ft->kind == TK_ARRAY;
    return array && ft == u;
  };
  /* An element of an array or a map, where, as with the official
     compiler, a null reference shows as NIL_TEXT.  */
  auto container_elem_str = [&] (Value el, const std::string &nil_text)
    -> tree {
    if (unalias (el.type)->kind != TK_PTR)
      return elem_str (el);
    tree p = save_to_tmp (fc, el.t);
    Value pv (p, el.type);
    pv.lvalue = DECL_P (p);
    tree r = fc.tmp (gcc_string_type ());
    fc.push_stmts ();
    /* As with the official compiler, an element that refers to a value of
       a type with a str() of its own prints as that, without `&`.  */
    VType *pe = unalias (el.type)->elem;
    FnInfo *custom;
    if (pe && has_custom_str (pe, &custom))
      {
	Value d (build_simple_mem_ref (p), pe);
	d.lvalue = true;
	Value ds = to_string (fc, d, UNKNOWN_LOCATION);
	fc.add (build2 (MODIFY_EXPR, gcc_string_type (), r,
			ds.ok () ? ds.t : build_v_string ("?")));
      }
    else
      fc.add (build2 (MODIFY_EXPR, gcc_string_type (), r, elem_str (pv)));
    tree some = fc.pop_stmts ();
    fc.add (build3 (COND_EXPR, void_type_node,
		    build2 (EQ_EXPR, boolean_type_node, p, null_pointer_node),
		    build2 (MODIFY_EXPR, gcc_string_type (), r,
			    build_v_string (nil_text)),
		    some));
    return r;
  };
  /* `NAME(INNER)`.  */
  auto wrap = [&] (const std::string &name, tree inner) -> tree {
    return cat (cat (build_v_string (name + "("), inner),
		build_v_string (")"));
  };
  Value x (px, t);
  x.lvalue = true;
  /* An alias prints as what it names, an aggregate inside `Alias(...)`.  */
  if (t->kind == TK_ALIAS)
    {
      Value b (px, u);
      b.lvalue = true;
      tree inner = elem_str_at (b, pi, true, boxed);
      set (alias_wraps (t) && !boxed ? wrap (t->name, inner) : inner);
      fc.add (build_return (fc, res));
      tree body = fc.pop_stmts ();
      finish_function (decl, body, fc.vars);
      return;
    }
  switch (u->kind)
    {
    case TK_STRUCT:
      {
	resolve_struct (u);
	complete_struct (u);
	/* As with the official compiler, `struct {` for an anonymous
	   struct and `union {` for an anonymous union.  */
	std::string head = t->name == "struct" || t->name == "union"
			   ? t->name + " {" : t->name + "{";
	/* The members of a union are not read: which holds the value is
	   not known.  The official compiler reads them all.  */
	if (u->st->fields.empty () || (u->st->is_union && !strict))
	  {
	    set (build_v_string (head + "}"));
	    break;
	  }
	/* The official compiler prints a struct type within itself once, and
	   further in as circular, also where it is not.  */
	tree depth = NULL_TREE;
	if (strict && !boxed)
	  {
	    depth = build_decl (UNKNOWN_LOCATION, VAR_DECL,
				get_identifier ("depth"), integer_type_node);
	    TREE_STATIC (depth) = 1;
	    TREE_USED (depth) = 1;
	    DECL_CONTEXT (depth) = decl;
	    DECL_ARTIFICIAL (depth) = 1;
	    set_decl_tls_model (depth, decl_default_tls_model (depth));
	    fc.vars.push_back (depth);
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (GE_EXPR, boolean_type_node, depth,
				    build_int_cst (integer_type_node, 2)),
			    build_return (fc, build_v_string ("<circular>")),
			    build_empty_stmt (UNKNOWN_LOCATION)));
	    fc.add (build2 (MODIFY_EXPR, integer_type_node, depth,
			    build2 (PLUS_EXPR, integer_type_node, depth,
				    integer_one_node)));
	  }
	set (build_v_string (head + "\n"));
	for (auto &fi : u->st->fields)
	  {
	    /* Fields marked @[str: skip] are left out.  */
	    bool skip = false;
	    if (fi.attrs)
	      for (auto &a : *fi.attrs)
		if (a.name == "str" && a.arg == "skip")
		  skip = true;
	    if (skip)
	      continue;
	    append (ind1);
	    append (build_v_string (fi.name + ": "));
	    Value fv (build3 (COMPONENT_REF, TREE_TYPE (fi.field), px, fi.field,
			      NULL_TREE), fi.type);
	    fv.lvalue = true;
	    /* An embedded reference, `&Inner`, prints as the struct, as with
	       the official compiler.  */
	    if (fi.is_embed && fi.type->kind == TK_PTR && fi.type->elem
		&& unalias (fi.type->elem)->kind == TK_STRUCT)
	      {
		Value dv (build_simple_mem_ref (fv.t), fi.type->elem);
		dv.lvalue = true;
		append (elem_str (dv, true, false));
		append (build_v_string ("\n"));
		continue;
	      }
	    /* As with the official compiler, a charptr prints as the string
	       that it refers to, C"text", and a byteptr as its address.  */
	    if (fi.is_c_ptr && fi.type->kind == TK_PTR && fi.type->elem)
	      {
		tree p = save_to_tmp (fc, fold_convert (ptr_type_node, fv.t));
		if (unalias (fi.type->elem) == unalias (bt.char_))
		  {
		    tree f = rt ("__v_string_from_cstr");
		    tree at = TREE_VALUE (TYPE_ARG_TYPES (TREE_TYPE (f)));
		    tree s = build3 (COND_EXPR, gcc_string_type (),
				     build2 (EQ_EXPR, boolean_type_node, p,
					     null_pointer_node),
				     build_v_string (""),
				     build_call_n (f, 1, fold_convert (at, p)));
		    append (cat (cat (build_v_string ("C\""), s),
				 build_v_string ("\"")));
		  }
		else
		  append (build_call_n (rt ("__v_ptr_hex"), 1, p));
		append (build_v_string ("\n"));
		continue;
	      }
	    /* As with the official V compiler, a field of an alias prints
	       as `Alias(value)`, an alias of a number included, unless the
	       alias has a str() method of its own or names another alias;
	       and the value of such a field, also inside an option or a
	       reference, is indented as the struct itself is.  */
	    VType *ft = fi.type;
	    /* An interface of a union that does not hold one.  */
	    if (u->st->is_union && unalias (ft)->kind == TK_IFACE)
	      {
		append (build3 (COND_EXPR, gcc_string_type (),
				build2 (EQ_EXPR, boolean_type_node,
					component (fv.t, "_itab"),
					null_pointer_node),
				build_v_string (boxed ? ft->name + "{}"
						: "unknown interface value"),
				elem_str (fv, true, false)));
		append (build_v_string ("\n"));
		continue;
	      }
	    /* An option of a reference that is none: &Option(&nil) elsewhere
	       with the official compiler.  */
	    if (strict && unalias (ft)->kind == TK_OPTION
		&& unalias (unalias (ft)->elem)->kind == TK_PTR)
	      {
		append (build3 (COND_EXPR, gcc_string_type (),
				build2 (NE_EXPR, boolean_type_node,
					component (fv.t, "state"),
					build_zero_cst
					  (unsigned_char_type_node)),
				build_v_string ("&Option(none)"),
				elem_str (fv, true, false)));
		append (build_v_string ("\n"));
		continue;
	      }
	    if (boxed)
	      {
		Value bv (fv.t, unalias (ft));
		bv.lvalue = true;
		append (elem_str (bv, unalias (ft)->kind != TK_FIXED));
		append (build_v_string ("\n"));
		continue;
	      }
	    VType *inner_t = ft;
	    while (inner_t && (inner_t->kind == TK_PTR
			       || inner_t->kind == TK_OPTION
			       || inner_t->kind == TK_RESULT))
	      inner_t = inner_t->elem;
	    if (ft->kind == TK_ALIAS && !alias_own_str (ft)
		&& unalias (ft)->kind != TK_FN
		&& !(ft->elem && ft->elem->kind == TK_ALIAS))
	      {
		Value bv (fv.t, unalias (ft));
		bv.lvalue = true;
		append (wrap (ft->name, elem_str_at (bv, pi, false, false)));
	      }
	    else if (inner_t && inner_t->kind == TK_ALIAS)
	      append (elem_str_at (fv, pi, false, ft->kind != TK_ALIAS));
	    else if (depth && array_of_itself (ft))
	      {
		fc.add (build2 (MODIFY_EXPR, integer_type_node, depth,
				build2 (PLUS_EXPR, integer_type_node, depth,
					integer_one_node)));
		append (elem_str (fv, true, false));
		fc.add (build2 (MODIFY_EXPR, integer_type_node, depth,
				build2 (MINUS_EXPR, integer_type_node, depth,
					integer_one_node)));
	      }
	    else
	      /* As with the official compiler, the elements of a fixed
		 array are indented as the struct is, not as its fields.  */
	      append (elem_str (fv, ft->kind != TK_FIXED, false));
	    append (build_v_string ("\n"));
	  }
	append (ind0);
	append (build_v_string ("}"));
	if (depth)
	  fc.add (build2 (MODIFY_EXPR, integer_type_node, depth,
			  build2 (MINUS_EXPR, integer_type_node, depth,
				  integer_one_node)));
	break;
      }
    case TK_ARRAY:
    case TK_FIXED:
      {
	/* The official compiler prints an array of interfaces that is an
	   element of its own as circular, though the element is the array as
	   it was then (see TK_IFACE).  */
	tree entered = NULL_TREE, edata = NULL_TREE;
	if (strict && u->kind == TK_ARRAY
	    && unalias (u->elem)->kind == TK_IFACE)
	  {
	    edata = save_to_tmp (fc, fold_convert (ptr_type_node,
						   arr_field (px, "data")));
	    entered = fc.tmp (integer_type_node);
	    fc.add (build2 (MODIFY_EXPR, integer_type_node, entered,
			    build_call_n (rt ("__v_str_enter"), 1, edata)));
	  }
	set (build_v_string ("["));
	tree idx = fc.make_var (v_int_type (), "i");
	fc.add (build2 (MODIFY_EXPR, v_int_type (), idx, isize_cst (0)));
	tree top = local_label (fc), brk = local_label (fc);
	tree len = u->kind == TK_FIXED ? isize_cst (u->len)
				       : arr_field (px, "len");
	fc.add (build1 (LABEL_EXPR, void_type_node, top));
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (GE_EXPR, boolean_type_node, idx, len),
			build1 (GOTO_EXPR, void_type_node, brk),
			build_empty_stmt (UNKNOWN_LOCATION)));
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (GT_EXPR, boolean_type_node, idx,
				isize_cst (0)),
			build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				cat (res, build_v_string (", "))),
			build_empty_stmt (UNKNOWN_LOCATION)));
	Value el;
	if (u->kind == TK_FIXED)
	  {
	    v_mark_addressable (px);
	    el = Value (build4 (ARRAY_REF, gcc_type (u->elem), px, idx,
				NULL_TREE, NULL_TREE), u->elem);
	  }
	else
	  el = index_array (fc, x, Value (idx, bt.int_), UNKNOWN_LOCATION,
			    false);
	/* A null reference: `nil` in an array, `&0`, with a `&` for each
	   level, in a fixed array.  */
	std::string nil_text = "nil";
	if (u->kind == TK_FIXED)
	  {
	    nil_text = "0";
	    for (VType *pt = unalias (u->elem); pt->kind == TK_PTR;
		 pt = unalias (pt->elem))
	      nil_text = "&" + nil_text;
	  }
	append (container_elem_str (el, nil_text));
	fc.add (build2 (MODIFY_EXPR, v_int_type (), idx,
			build2 (PLUS_EXPR, v_int_type (), idx,
				isize_cst (1))));
	fc.add (build1 (GOTO_EXPR, void_type_node, top));
	fc.add (build1 (LABEL_EXPR, void_type_node, brk));
	append (build_v_string ("]"));
	if (entered)
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (EQ_EXPR, boolean_type_node, entered,
				  integer_zero_node),
			  build_call_n (rt ("__v_str_leave"), 1, edata),
			  build_empty_stmt (UNKNOWN_LOCATION)));
	break;
      }
    case TK_MAP:
      {
	set (build_v_string ("{"));
	tree idx = fc.make_var (v_int_type (), "i");
	tree kp = fc.make_var (ptr_type_node, "kp");
	tree vp = fc.make_var (ptr_type_node, "vp");
	tree first = fc.make_var (boolean_type_node, "first");
	v_mark_addressable (kp);
	v_mark_addressable (vp);
	fc.add (build2 (MODIFY_EXPR, v_int_type (), idx, isize_cst (0)));
	fc.add (build2 (MODIFY_EXPR, boolean_type_node, first,
			boolean_true_node));
	tree top = local_label (fc), brk = local_label (fc);
	fc.add (build1 (LABEL_EXPR, void_type_node, top));
	fc.add (build2 (MODIFY_EXPR, v_int_type (), idx,
			build_call_n (rt ("__v_map_next"), 4, px, idx,
				      build_fold_addr_expr (kp),
				      build_fold_addr_expr (vp))));
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (LT_EXPR, boolean_type_node, idx,
				isize_cst (0)),
			build1 (GOTO_EXPR, void_type_node, brk),
			build_empty_stmt (UNKNOWN_LOCATION)));
	fc.add (build3 (COND_EXPR, void_type_node, first,
			build2 (MODIFY_EXPR, boolean_type_node, first,
				boolean_false_node),
			build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				cat (res, build_v_string (", ")))));
	/* Like the official V compiler, the keys and values of a map print
	   as what their aliases name, also inside options.  */
	auto plain = [] (VType *e) -> VType * {
	  if (e->kind == TK_OPTION && e->elem && e->elem->kind == TK_ALIAS)
	    return option_of (unalias (e->elem));
	  return unalias (e);
	};
	VType *kt = plain (u->elem), *vt = plain (u->elem2);
	Value k (fold_build1 (VIEW_CONVERT_EXPR, gcc_type (kt),
			      build_simple_mem_ref
				(fold_convert (build_pointer_type
					       (gcc_type (u->elem)), kp))),
		 kt);
	Value v (fold_build1 (VIEW_CONVERT_EXPR, gcc_type (vt),
			      build_simple_mem_ref
				(fold_convert (build_pointer_type
					       (gcc_type (u->elem2)), vp))),
		 vt);
	append (elem_str (k));
	append (build_v_string (": "));
	append (container_elem_str (v, "nil"));
	fc.add (build1 (GOTO_EXPR, void_type_node, top));
	fc.add (build1 (LABEL_EXPR, void_type_node, brk));
	append (build_v_string ("}"));
	break;
      }
    case TK_PTR:
      {
	VType *e = u->elem;
	tree is_null = build2 (EQ_EXPR, boolean_type_node, px,
			       null_pointer_node);
	fc.push_stmts ();
	Value d (build_simple_mem_ref (px), e);
	d.lvalue = true;
	FnInfo *custom;
	tree inner;
	if (has_custom_str (e, &custom))
	  inner = to_string (fc, d, UNKNOWN_LOCATION).t;
	else
	  /* What it refers to as an element: quoted strings, &42.  */
	  inner = elem_str_at (d, pi);
	/* A reference already being printed is a cycle.  */
	tree vp = str_guard_key (px, e);
	fc.push_stmts ();
	fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			boxed ? inner : cat (build_v_string ("&"), inner)));
	fc.add (build_call_n (rt ("__v_str_leave"), 1, vp));
	tree print = fc.pop_stmts ();
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (NE_EXPR, boolean_type_node,
				build_call_n (rt ("__v_str_enter"), 1, vp),
				integer_zero_node),
			build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				build_v_string ("&<circular>")),
			print));
	tree nn = fc.pop_stmts ();
	fc.add (build3 (COND_EXPR, void_type_node, is_null,
			build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				build_v_string ("&nil")), nn));
	break;
      }
    case TK_SUM:
      {
	const std::vector<VType *> &vs = sum_variants (u);
	/* Like the official V compiler, without its module.  */
	std::string sum_name = unqualified_name (t->name);
	tree chain = build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			     build_v_string (sum_name + "(unknown)"));
	for (size_t i = vs.size (); i-- > 0;)
	  {
	    fc.push_stmts ();
	    const std::vector<std::string> &vn = sum_variant_names (u);
	    bool named = i < vn.size () && !vn[i].empty ()
			 && (!vs[i] || vn[i] != vs[i]->name);
	    std::string prefix = named ? variant_type_name (t, vn[i])
				       : sum_name;
	    if (!vs[i] || unalias (vs[i])->kind == TK_VOID)
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			      build_v_string (prefix)));
	    else
	      {
		char nm[32];
		snprintf (nm, sizeof nm, "_v%u", (unsigned) i);
		tree uf = component (px, "_u");
		tree pf = find_field (TREE_TYPE (uf), nm);
		Value pv (build3 (COMPONENT_REF, TREE_TYPE (pf), uf, pf,
				  NULL_TREE), vs[i]);
		pv.lvalue = true;
		tree inner;
		VType *vb = unalias (vs[i]);
		if (boxed)
		  inner = elem_str_at (pv, pi, true, false);
		else if (named || vs[i]->kind != TK_ALIAS)
		  inner = elem_str (pv);
		else
		  {
		    /* As with the official V compiler, a variant of an alias
		       prints as `Alias(value)`, but one of a string or a
		       rune as the quoted value.  */
		    Value bv (pv.t, vb);
		    bv.lvalue = true;
		    inner = elem_str (bv);
		    if (vb->kind != TK_STRING
			&& !(vb->kind == TK_INT && vb->is_rune))
		      inner = wrap (unqualified_name (vs[i]->name), inner);
		  }
		fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				cat (cat (build_v_string (prefix + "("), inner),
				     build_v_string (")"))));
	      }
	    tree br = fc.pop_stmts ();
	    chain = build3 (COND_EXPR, void_type_node,
			    build2 (EQ_EXPR, boolean_type_node,
				    component (px, "_typ"),
				    build_int_cst (unsigned_type_node, i)),
			    br, chain);
	  }
	fc.add (chain);
	break;
      }
    case TK_IFACE:
      {
	/* Dispatch through the dynamic type's string thunk.  */
	tree itab = component (px, "_itab");
	tree ti = fold_convert (build_pointer_type (typeinfo_type ()),
				build_simple_mem_ref
				  (fold_convert (build_pointer_type
						 (ptr_type_node), itab)));
	tree sf = component (build_simple_mem_ref (ti), "str");
	tree ft = build_function_type_list (gcc_string_type (), ptr_type_node,
					    integer_type_node, NULL_TREE);
	tree call = build_call_n (fold_convert (build_pointer_type (ft), sf), 2,
				  component (px, "_object"), pi);
	tree inner = call;
	if (boxed)
	  inner = build_call_n (boxed_iface_str_decl (), 3,
				fold_convert (ptr_type_node, ti),
				component (px, "_object"), pi);
	else if (t != bt.ierror)
	  inner = cat (cat (build_v_string (t->name + "("), call),
		       build_v_string (")"));
	/* An object already being printed is a cycle, which the official
	   compiler prints as <circular> too.  */
	tree vp = fold_convert (ptr_type_node, component (px, "_object"));
	fc.push_stmts ();
	fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, inner));
	fc.add (build_call_n (rt ("__v_str_leave"), 1, vp));
	tree print = fc.pop_stmts ();
	tree guarded = build3 (COND_EXPR, void_type_node,
			       build2 (NE_EXPR, boolean_type_node,
				       build_call_n (rt ("__v_str_enter"), 1,
						     vp),
				       integer_zero_node),
			       build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				       build_v_string ("<circular>")),
			       print);
	if (strict)
	  {
	    /* What holds an array that is being printed, by its elements.  */
	    VType *self = array_of (t);
	    tree sp = build_pointer_type (gcc_type (self));
	    tree data = fold_convert
			  (ptr_type_node,
			   arr_field (build_simple_mem_ref
					(fold_convert (sp, component
							     (px, "_object"))),
				      "data"));
	    tree inside = fc.tmp (boolean_type_node);
	    fc.push_stmts ();
	    tree sd = save_to_tmp (fc, data);
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (NE_EXPR, boolean_type_node,
				    build_call_n (rt ("__v_str_enter"), 1, sd),
				    integer_zero_node),
			    build2 (MODIFY_EXPR, boolean_type_node, inside,
				    boolean_true_node),
			    build_call_n (rt ("__v_str_leave"), 1, sd)));
	    tree look = fc.pop_stmts ();
	    tree print_it = guarded;
	    fc.push_stmts ();
	    fc.add (build2 (MODIFY_EXPR, boolean_type_node, inside,
			    boolean_false_node));
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (EQ_EXPR, boolean_type_node,
				    fold_convert (ptr_type_node, ti),
				    fold_convert (ptr_type_node,
						  build_fold_addr_expr
						    (typeinfo_decl (self)))),
			    look, build_empty_stmt (UNKNOWN_LOCATION)));
	    fc.add (build3 (COND_EXPR, void_type_node, inside,
			    build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				    build_v_string ("<circular>")),
			    print_it));
	    guarded = fc.pop_stmts ();
	  }
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (EQ_EXPR, boolean_type_node, itab,
				null_pointer_node),
			build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				build_v_string ("nil")),
			guarded));
	break;
      }
    case TK_OPTION:
    case TK_RESULT:
      {
	const char *kind = u->kind == TK_OPTION ? "Option" : "Result";
	tree ok = build2 (EQ_EXPR, boolean_type_node, component (px, "state"),
			  build_int_cst (unsigned_char_type_node, 0));
	fc.push_stmts ();
	if (unalias (u->elem)->kind == TK_VOID)
	  set (build_v_string (std::string (kind) + "()"));
	else if (alias_of_scalar (u->elem) && !alias_own_str (u->elem))
	  {
	    /* Like the official V compiler: Option(Alias(1)), where the
	       alias alone prints as its value.  */
	    Value d (component (px, "data"), unalias (u->elem));
	    d.lvalue = true;
	    set (wrap (kind, boxed ? elem_str_at (d, pi, false, true)
			     : wrap (u->elem->name,
				     elem_str_at (d, pi, false, false))));
	  }
	else if (u->kind == TK_OPTION && unalias (u->elem)->kind == TK_PTR)
	  {
	    /* As the official compiler: &Option(42) for a ?&int.  */
	    tree p = component (px, "data");
	    Value d (build_simple_mem_ref (p), unalias (u->elem)->elem);
	    d.lvalue = true;
	    /* A reference already being printed is a cycle.  */
	    tree vp = str_guard_key (p, unalias (u->elem)->elem);
	    fc.push_stmts ();
	    set (cat (cat (build_v_string ("&Option("), payload_str (d)),
		      build_v_string (")")));
	    fc.add (build_call_n (rt ("__v_str_leave"), 1, vp));
	    tree print = fc.pop_stmts ();
	    fc.push_stmts ();
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (NE_EXPR, boolean_type_node,
				    build_call_n (rt ("__v_str_enter"), 1, vp),
				    integer_zero_node),
			    build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				    build_v_string ("&Option(<circular>)")),
			    print));
	    tree some = fc.pop_stmts ();
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (EQ_EXPR, boolean_type_node, p,
				    null_pointer_node),
			    build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				    build_v_string ("&Option(&nil)")),
			    some));
	  }
	else
	  {
	    Value d (component (px, "data"), u->elem);
	    d.lvalue = true;
	    set (cat (cat (build_v_string (std::string (kind) + "("),
			   payload_str (d)), build_v_string (")")));
	  }
	tree okb = fc.pop_stmts ();
	fc.push_stmts ();
	if (u->kind == TK_RESULT)
	  {
	    Value err (component (px, "err"), bt.ierror);
	    Value es = to_string (fc, err, UNKNOWN_LOCATION);
	    set (cat (cat (build_v_string ("Result(error: "),
			   es.ok () ? es.t : build_v_string ("")),
		      build_v_string (")")));
	  }
	else
	  set (build_v_string (unalias (u->elem)->kind != TK_PTR
			       ? "Option(none)"
			       : strict ? "&Option(&nil)" : "&Option(none)"));
	tree nob = fc.pop_stmts ();
	fc.add (build3 (COND_EXPR, void_type_node, ok, okb, nob));
	break;
      }
    case TK_TUPLE:
      {
	set (build_v_string ("("));
	tree f = TYPE_FIELDS (gcc_type (u));
	for (size_t i = 0; i < u->elems.size (); i++, f = DECL_CHAIN (f))
	  {
	    if (i)
	      append (build_v_string (", "));
	    Value ev (build3 (COMPONENT_REF, TREE_TYPE (f), px, f, NULL_TREE),
		      u->elems[i]);
	    append (elem_str (ev));
	  }
	append (build_v_string (")"));
	break;
      }
    default:
      {
	Value s = to_string (fc, x, UNKNOWN_LOCATION, true, 0);
	set (s.ok () ? s.t : build_v_string ("?"));
	break;
      }
    }
  fc.add (build_return (fc, res));
  tree body = fc.pop_stmts ();
  finish_function (decl, body, fc.vars);
}

/* The function that converts a T to a string, with BOXED as boxed_str_fns
   has it.  The issue-compatible mode prints some values otherwise than
   other modules of the program may, so its functions are local.  */

tree
str_fn_decl (VType *t, bool boxed)
{
  auto &fns = boxed ? boxed_str_fns : str_fns;
  auto it = fns.find (t);
  if (it != fns.end ())
    return it->second;
  tree ft = build_function_type_list (gcc_string_type (), gcc_type (t),
				      integer_type_node, NULL_TREE);
  bool strict = flag_v_issue_compatible;
  tree decl = new_function ((boxed ? "__v_boxed_str_" : "__v_str_")
			    + type_symbol (t), ft, !strict, !strict);
  fns[t] = decl;
  queue_job ([=] () { gen_str_body (decl, t, boxed); });
  return decl;
}

/* Once nothing else is left to emit, emit the function that prints what an
   interface holds as boxed_str_fns has it, for the types that the module
   puts in interfaces; others print as they do elsewhere.  Return whether
   it did.  */

bool
emit_boxed_iface_str ()
{
  if (!boxed_iface_fn || boxed_iface_emitted)
    return false;
  boxed_iface_emitted = true;
  tree decl = boxed_iface_fn;
  current_function_decl = decl;
  allocate_struct_function (decl, false);
  tree parms[3];
  static const char *const names[] = { "ti", "obj", "indent" };
  for (int i = 0; i < 3; i++)
    {
      tree pt = i < 2 ? ptr_type_node : integer_type_node;
      parms[i] = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			     get_identifier (names[i]), pt);
      DECL_ARG_TYPE (parms[i]) = pt;
      DECL_CONTEXT (parms[i]) = decl;
      if (i)
	DECL_CHAIN (parms[i - 1]) = parms[i];
    }
  DECL_ARGUMENTS (decl) = parms[0];
  FnCtx fc;
  fc.fndecl = decl;
  fc.push_scope ();
  fc.push_stmts ();
  std::map<std::string, VType *> types;
  for (auto &kv : typeinfos)
    if (unalias (kv.first)->kind != TK_IFACE)
      types[type_identity (kv.first)] = kv.first;
  for (auto &kv : types)
    {
      VType *t = kv.second, *u = unalias (t);
      fc.push_stmts ();
      Value v (build_simple_mem_ref (fold_convert
				     (build_pointer_type (gcc_type (t)),
				      parms[1])), t);
      v.lvalue = true;
      FnInfo *custom = nullptr;
      bool has = has_custom_str (t, &custom);
      if (has && custom && custom->decl
	  && find_attr (custom->decl->attrs, "unsafe"))
	has = false;
      bool aggregate = u->kind == TK_STRUCT || u->kind == TK_ARRAY
		       || u->kind == TK_MAP || u->kind == TK_SUM
		       || u->kind == TK_FIXED || u->kind == TK_OPTION;
      Value s = !has && aggregate
		? Value (build_call_n (str_fn_decl (t, true), 2, v.t,
				       parms[2]), bt.string)
		: to_string (fc, v, UNKNOWN_LOCATION, false, 0);
      if (s.ok ())
	fc.add (build_return (fc, s.t));
      tree body = fc.pop_stmts ();
      if (s.ok ())
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (EQ_EXPR, boolean_type_node, parms[0],
				fold_convert (ptr_type_node,
					      build_fold_addr_expr
						(typeinfo_decl (t)))),
			body, build_empty_stmt (UNKNOWN_LOCATION)));
    }
  tree ti = fold_convert (build_pointer_type (typeinfo_type ()), parms[0]);
  tree ft = build_function_type_list (gcc_string_type (), ptr_type_node,
				      integer_type_node, NULL_TREE);
  fc.add (build_return (fc, build_call_n
			(fold_convert (build_pointer_type (ft),
				       component (build_simple_mem_ref (ti),
						  "str")), 2,
			 parms[1], parms[2])));
  tree body = fc.pop_stmts ();
  finish_function (decl, body, fc.vars);
  return true;
}

tree
enum_name_fn (VType *t)
{
  auto it = enum_fns.find (t);
  if (it != enum_fns.end ())
    return it->second;
  tree gt = gcc_type (t);
  tree ft = build_function_type_list (gcc_string_type (), gt, NULL_TREE);
  tree decl = new_function ("__v_enum_str_" + type_symbol (t), ft, true);
  enum_fns[t] = decl;
  queue_job ([=] () {
    current_function_decl = decl;
    allocate_struct_function (decl, false);
    tree p = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("v"),
			 gt);
    DECL_ARG_TYPE (p) = gt;
    DECL_CONTEXT (p) = decl;
    DECL_ARGUMENTS (decl) = p;
    FnCtx fc;
    fc.fndecl = decl;
    fc.push_scope ();
    fc.push_stmts ();
    resolve_enum (t);
    if (t->en->is_flag)
      {
	tree res = fc.make_var (gcc_string_type (), "res");
	fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res,
			build_v_string ("")));
	for (size_t i = 0; i < t->en->names.size (); i++)
	  {
	    tree has = build2 (NE_EXPR, boolean_type_node,
			       build2 (BIT_AND_EXPR, gt, p,
				       build_int_cst (gt, t->en->values[i])),
			       build_int_cst (gt, 0));
	    tree sep = build3 (COND_EXPR, gcc_string_type (),
			       build2 (EQ_EXPR, boolean_type_node,
				       str_field (res, "len"), isize_cst (0)),
			       build_v_string ("."),
			       build_v_string (" | ."));
	    fc.add (build3 (COND_EXPR, void_type_node, has,
			    build2 (MODIFY_EXPR, TREE_TYPE (res), res,
				    cat (cat (res, sep),
					 build_v_string (t->en->names[i]))),
			    build_empty_stmt (UNKNOWN_LOCATION)));
	  }
	/* As with the official V compiler, Perm{.read | .write}, without
	   the module of the type.  */
	std::string short_name = t->name.substr (t->name.rfind ('.') + 1);
	fc.add (build_return (fc, cat (cat (build_v_string (short_name
							    + "{"),
					    res),
				       build_v_string ("}"))));
      }
    else
      {
	/* A value that names no member prints as its number, like V.  */
	tree chain = build_return (fc, build_call_n
				       (rt ("__v_i64_str"), 1,
					fold_convert (long_long_integer_type_node,
						      p)));
	for (size_t i = t->en->names.size (); i-- > 0;)
	  chain = build3 (COND_EXPR, void_type_node,
			  build2 (EQ_EXPR, boolean_type_node, p,
				  build_int_cst (gt, t->en->values[i])),
			  build_return (fc, build_v_string (t->en->names[i])),
			  chain);
	fc.add (chain);
      }
    tree body = fc.pop_stmts ();
    finish_function (decl, body, fc.vars);
  });
  return decl;
}

/* ---------------------------------------------------------------------
   Equality.  */

static void
gen_eq_body (tree decl, VType *t)
{
  current_function_decl = decl;
  allocate_struct_function (decl, false);
  tree gt = gcc_type (t);
  tree pa = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("a"), gt);
  tree pb = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("b"), gt);
  DECL_ARG_TYPE (pa) = gt;
  DECL_ARG_TYPE (pb) = gt;
  DECL_CONTEXT (pa) = decl;
  DECL_CONTEXT (pb) = decl;
  DECL_CHAIN (pa) = pb;
  DECL_ARGUMENTS (decl) = pa;
  FnCtx fc;
  fc.fndecl = decl;
  fc.push_scope ();
  fc.push_stmts ();
  VType *u = unalias (t);
  tree ret_false = build_return (fc, boolean_false_node);
  auto require = [&] (tree cond) {
    fc.add (build3 (COND_EXPR, void_type_node,
		    build1 (TRUTH_NOT_EXPR, boolean_type_node, cond),
		    ret_false, build_empty_stmt (UNKNOWN_LOCATION)));
  };
  auto eq_of = [&] (Value x, Value y) -> tree {
    Value e = build_eq (fc, x, y, UNKNOWN_LOCATION, false);
    return e.ok () ? e.t : boolean_false_node;
  };
  switch (u->kind)
    {
    case TK_STRUCT:
      {
	resolve_struct (u);
	complete_struct (u);
	if (u->st->is_union)
	  {
	    tree c = build_call_expr (builtin_decl_explicit (BUILT_IN_MEMCMP),
				      3, build_fold_addr_expr (pa),
				      build_fold_addr_expr (pb),
				      TYPE_SIZE_UNIT (gt));
	    v_mark_addressable (pa);
	    v_mark_addressable (pb);
	    require (build2 (EQ_EXPR, boolean_type_node, c,
			     integer_zero_node));
	    break;
	  }
	for (auto &fi : u->st->fields)
	  {
	    Value x (build3 (COMPONENT_REF, TREE_TYPE (fi.field), pa, fi.field,
			     NULL_TREE), fi.type);
	    Value y (build3 (COMPONENT_REF, TREE_TYPE (fi.field), pb, fi.field,
			     NULL_TREE), fi.type);
	    x.lvalue = y.lvalue = true;
	    require (eq_of (x, y));
	  }
	break;
      }
    case TK_ARRAY:
    case TK_FIXED:
      {
	tree len = u->kind == TK_FIXED ? isize_cst (u->len)
				       : arr_field (pa, "len");
	if (u->kind == TK_ARRAY)
	  require (build2 (EQ_EXPR, boolean_type_node, arr_field (pa, "len"),
			   arr_field (pb, "len")));
	tree idx = fc.make_var (v_int_type (), "i");
	fc.add (build2 (MODIFY_EXPR, v_int_type (), idx, isize_cst (0)));
	tree top = local_label (fc), brk = local_label (fc);
	fc.add (build1 (LABEL_EXPR, void_type_node, top));
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (GE_EXPR, boolean_type_node, idx, len),
			build1 (GOTO_EXPR, void_type_node, brk),
			build_empty_stmt (UNKNOWN_LOCATION)));
	Value x, y;
	if (u->kind == TK_FIXED)
	  {
	    v_mark_addressable (pa);
	    v_mark_addressable (pb);
	    x = Value (build4 (ARRAY_REF, gcc_type (u->elem), pa, idx,
			       NULL_TREE, NULL_TREE), u->elem);
	    y = Value (build4 (ARRAY_REF, gcc_type (u->elem), pb, idx,
			       NULL_TREE, NULL_TREE), u->elem);
	  }
	else
	  {
	    Value av (pa, t), bv (pb, t);
	    av.lvalue = bv.lvalue = true;
	    x = index_array (fc, av, Value (idx, bt.int_), UNKNOWN_LOCATION,
			     false);
	    y = index_array (fc, bv, Value (idx, bt.int_), UNKNOWN_LOCATION,
			     false);
	  }
	require (eq_of (x, y));
	fc.add (build2 (MODIFY_EXPR, v_int_type (), idx,
			build2 (PLUS_EXPR, v_int_type (), idx,
				isize_cst (1))));
	fc.add (build1 (GOTO_EXPR, void_type_node, top));
	fc.add (build1 (LABEL_EXPR, void_type_node, brk));
	break;
      }
    case TK_MAP:
      {
	/* Value comparison callback.  */
	VType *vt = u->elem2;
	tree vgt = gcc_type (vt);
	tree cbt = build_function_type_list (boolean_type_node, ptr_type_node,
					     ptr_type_node, NULL_TREE);
	/* One for each type of values, which maps of other keys share.  */
	static std::map<std::string, tree> eqps;
	std::string cbname = "__v_eqp_" + type_symbol (vt);
	tree &cb_slot = eqps[cbname];
	bool made = cb_slot != NULL_TREE;
	if (!made)
	  cb_slot = new_function (cbname, cbt, true);
	tree cb = cb_slot;
	/* The official compiler looks an array up in the second map again
	   once it is compared, which an operator may delete.  */
	tree len = NULL_TREE;
	if (flag_v_issue_compatible && unalias (vt)->kind == TK_ARRAY)
	  len = save_to_tmp (fc, build_call_n (rt ("__v_map_len"), 1, pb));
	auto equal = [&] () {
	  require (build_call_n (rt ("__v_map_eq"), 3, pa, pb,
				 build_fold_addr_expr (cb)));
	  if (len)
	    require (build2 (EQ_EXPR, boolean_type_node, len,
			     build_call_n (rt ("__v_map_len"), 1, pb)));
	};
	if (made)
	  {
	    equal ();
	    break;
	  }
	queue_job ([=] () {
	  current_function_decl = cb;
	  allocate_struct_function (cb, false);
	  tree x = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			       get_identifier ("x"), ptr_type_node);
	  tree y = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			       get_identifier ("y"), ptr_type_node);
	  DECL_ARG_TYPE (x) = DECL_ARG_TYPE (y) = ptr_type_node;
	  DECL_CONTEXT (x) = DECL_CONTEXT (y) = cb;
	  DECL_CHAIN (x) = y;
	  DECL_ARGUMENTS (cb) = x;
	  FnCtx c;
	  c.fndecl = cb;
	  c.push_scope ();
	  c.push_stmts ();
	  tree pt = build_pointer_type (vgt);
	  Value xv (build_simple_mem_ref (fold_convert (pt, x)), vt);
	  Value yv (build_simple_mem_ref (fold_convert (pt, y)), vt);
	  Value e = build_eq (c, xv, yv, UNKNOWN_LOCATION, false);
	  c.add (build_return (c, e.ok () ? e.t : boolean_false_node));
	  tree body = c.pop_stmts ();
	  finish_function (cb, body, c.vars);
	});
	equal ();
	break;
      }
    case TK_SUM:
      {
	require (build2 (EQ_EXPR, boolean_type_node, component (pa, "_typ"),
			 component (pb, "_typ")));
	const std::vector<VType *> &vs = sum_variants (u);
	tree chain = build_empty_stmt (UNKNOWN_LOCATION);
	for (size_t i = vs.size (); i-- > 0;)
	  {
	    if (!vs[i] || unalias (vs[i])->kind == TK_VOID)
	      continue;
	    fc.push_stmts ();
	    char nm[32];
	    snprintf (nm, sizeof nm, "_v%u", (unsigned) i);
	    tree ua = component (pa, "_u"), ub = component (pb, "_u");
	    tree pf = find_field (TREE_TYPE (ua), nm);
	    Value x (build3 (COMPONENT_REF, TREE_TYPE (pf), ua, pf, NULL_TREE),
		     vs[i]);
	    Value y (build3 (COMPONENT_REF, TREE_TYPE (pf), ub, pf, NULL_TREE),
		     vs[i]);
	    x.lvalue = y.lvalue = true;
	    require (eq_of (x, y));
	    tree br = fc.pop_stmts ();
	    chain = build3 (COND_EXPR, void_type_node,
			    build2 (EQ_EXPR, boolean_type_node,
				    component (pa, "_typ"),
				    build_int_cst (unsigned_type_node, i)),
			    br, chain);
	  }
	fc.add (chain);
	break;
      }
    case TK_OPTION:
    case TK_RESULT:
      {
	require (build2 (EQ_EXPR, boolean_type_node, component (pa, "state"),
			 component (pb, "state")));
	if (unalias (u->elem)->kind != TK_VOID)
	  {
	    fc.push_stmts ();
	    Value x (component (pa, "data"), u->elem);
	    Value y (component (pb, "data"), u->elem);
	    require (eq_of (x, y));
	    tree br = fc.pop_stmts ();
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (EQ_EXPR, boolean_type_node,
				    component (pa, "state"),
				    build_int_cst (unsigned_char_type_node,
						   0)),
			    br, build_empty_stmt (UNKNOWN_LOCATION)));
	  }
	break;
      }
    case TK_TUPLE:
      {
	tree f = TYPE_FIELDS (gt);
	for (size_t i = 0; i < u->elems.size (); i++, f = DECL_CHAIN (f))
	  {
	    Value x (build3 (COMPONENT_REF, TREE_TYPE (f), pa, f, NULL_TREE),
		     u->elems[i]);
	    Value y (build3 (COMPONENT_REF, TREE_TYPE (f), pb, f, NULL_TREE),
		     u->elems[i]);
	    require (eq_of (x, y));
	  }
	break;
      }
    case TK_IFACE:
      {
	/* As with the official compiler, what the two hold: values of the
	   same type that are equal, or the same object, or nothing.  */
	tree oa = component (pa, "_object"), ob = component (pb, "_object");
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (EQ_EXPR, boolean_type_node, oa, ob),
			build_return (fc, boolean_true_node),
			build_empty_stmt (UNKNOWN_LOCATION)));
	tree ia = fold_convert (ptr_type_node, component (pa, "_itab"));
	tree ib = fold_convert (ptr_type_node, component (pb, "_itab"));
	require (build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
			 build2 (NE_EXPR, boolean_type_node, ia,
				 null_pointer_node),
			 build2 (NE_EXPR, boolean_type_node, ib,
				 null_pointer_node)));
	tree tpp = build_pointer_type (build_pointer_type (typeinfo_type ()));
	tree ta = build_simple_mem_ref (fold_convert (tpp, ia));
	tree tb = build_simple_mem_ref (fold_convert (tpp, ib));
	/* Each type has an equality function of its own, which the type
	   information of references to it has as well.  */
	tree eqp = component (build_simple_mem_ref (ta), "eq");
	require (build2 (EQ_EXPR, boolean_type_node, eqp,
			 component (build_simple_mem_ref (tb), "eq")));
	require (build2 (NE_EXPR, boolean_type_node, eqp, null_pointer_node));
	tree eft = build_function_type_list (boolean_type_node, ptr_type_node,
					     ptr_type_node, NULL_TREE);
	fc.add (build_return (fc, build_call_n (fold_convert
						(build_pointer_type (eft),
						 eqp), 2, oa, ob)));
      }
      break;
    default:
      require (eq_of (Value (pa, t), Value (pb, t)));
      break;
    }
  fc.add (build_return (fc, boolean_true_node));
  tree body = fc.pop_stmts ();
  finish_function (decl, body, fc.vars);
}

tree
eq_fn_decl (VType *t)
{
  auto it = eq_fns.find (t);
  if (it != eq_fns.end ())
    return it->second;
  tree gt = gcc_type (t);
  tree ft = build_function_type_list (boolean_type_node, gt, gt, NULL_TREE);
  tree decl = new_function ("__v_eq_" + type_symbol (t), ft, true);
  eq_fns[t] = decl;
  queue_job ([=] () { gen_eq_body (decl, t); });
  return decl;
}

/* ---------------------------------------------------------------------
   Closures.  */

tree
closure_tramp (FnCtx &fc, tree fnaddr, tree env, VType *fn_t)
{
  /* A thunk of libv's, which passes ENV in the static chain register.  */
  if (closure_thunks_p ())
    return fold_convert (gcc_type (fn_t),
			 build_call_n (rt ("__v_closure_new"), 2,
				       fold_convert (ptr_type_node, fnaddr),
				       fold_convert (ptr_type_node, env)));
  unsigned size = TRAMPOLINE_SIZE;
  if (size < 64)
    size = 64;
  tree tramp = save_to_tmp (fc, build_call_n (rt ("__v_closure_alloc"), 1,
					      isize_cst (size)));
  fc.add (build_call_expr (builtin_decl_explicit
			   (BUILT_IN_INIT_HEAP_TRAMPOLINE), 3, tramp, fnaddr,
			   fold_convert (ptr_type_node, env)));
  tree adj = build_call_expr (builtin_decl_explicit
			      (BUILT_IN_ADJUST_TRAMPOLINE), 1, tramp);
  return fold_convert (gcc_type (fn_t), adj);
}

} // namespace vfe
