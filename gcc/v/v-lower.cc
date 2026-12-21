/* v-lower.cc -- Lowering of V functions and statements to GENERIC.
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
#include "cgraph.h"
#include "function.h"
#include "toplev.h"
#include "varasm.h"
#include "attribs.h"
#include "v-lower.h"

namespace vfe {

Module *start_compilation (unsigned n, const char **names);

Value
error_value ()
{
  Value v;
  v.t = error_mark_node;
  v.type = bt.err;
  return v;
}

/* Report at LOC what breaks a rule that gvc has and the official V
   compiler does not, or only warns or notes about: an error, but with
   -fv-issue-compatible what the official compiler reports, UPSTREAM,
   if anything.  Returns whether it reported an error, after which the
   caller gives up the construct.  */

static bool ATTRIBUTE_GCC_DIAG (3, 0)
stricter_rule_va (location_t loc, Upstream upstream, const char *gmsgid,
		  va_list *ap)
{
  diagnostics::kind kind = diagnostics::kind::error;
  if (flag_v_issue_compatible)
    switch (upstream)
      {
      case Upstream::error:
	break;
      case Upstream::warning:
	kind = diagnostics::kind::warning;
	break;
      case Upstream::note:
	kind = diagnostics::kind::note;
	break;
      case Upstream::none:
	return false;
      }
  auto_diagnostic_group d;
  emit_diagnostic_valist (kind, loc, 0, gmsgid, ap);
  return kind == diagnostics::kind::error;
}

bool
stricter_rule (location_t loc, Upstream upstream, const char *gmsgid, ...)
{
  va_list ap;
  va_start (ap, gmsgid);
  bool r = stricter_rule_va (loc, upstream, gmsgid, &ap);
  va_end (ap);
  return r;
}

/* As stricter_rule, for a rule about what only unsafe code may do, which the
   body of an @[unsafe] function has to keep where the official compiler has
   the rule too.  */

bool
unsafe_rule (const FnCtx &fc, location_t loc, Upstream upstream,
	     const char *gmsgid, ...)
{
  if (fc.unsafe_fn && upstream == Upstream::none)
    return false;
  va_list ap;
  va_start (ap, gmsgid);
  bool r = stricter_rule_va (loc, upstream, gmsgid, &ap);
  va_end (ap);
  return r;
}

/* What the official compiler reports of a rule about what only unsafe code may
   do, UPSTREAM, in the function being lowered: nothing in a generic one.  */

Upstream
unless_generic (const FnCtx &fc, Upstream upstream)
{
  return fc.subst.empty () ? upstream : Upstream::none;
}

/* ---------------------------------------------------------------------
   FnCtx.  */

void
FnCtx::add (tree stmt)
{
  if (stmt == NULL_TREE || stmt == error_mark_node)
    return;
  gcc_assert (!stmts.empty ());
  append_to_statement_list_force (stmt, &stmts.back ());
}

void
FnCtx::push_stmts ()
{
  stmts.push_back (alloc_stmt_list ());
}

tree
FnCtx::pop_stmts ()
{
  tree t = stmts.back ();
  stmts.pop_back ();
  return t;
}

void
FnCtx::push_scope ()
{
  scopes.emplace_back ();
}

void
FnCtx::pop_scope ()
{
  /* The casts that an assignment in the scope ended hold again outside
     it, as in the other branch of an if, and with the official compiler
     also after the statement that the scope is in, unless that is a loop, but
     as weak ones: what the place holds is checked where it is read.  */
  bool ends_outside = !scopes.back ().is_block || scopes.back ().is_loop;
  std::vector<std::pair<size_t, SmartCast> > back
    = scopes.back ().ended_casts;
  std::vector<std::pair<size_t, SmartCast> > hidden
    = scopes.back ().hidden_casts;
  std::vector<std::string> after = scopes.back ().end_after;
  std::vector<std::string> weaker = scopes.back ().weaken_after;
  std::vector<std::string> weakened = scopes.back ().weakened;
  scopes.pop_back ();
  /* Nor is one weak in the other branch.  */
  for (auto &p : weakened)
    {
      for (auto &sc : scopes)
	for (auto &c : sc.casts)
	  if (c.path == p)
	    c.weakened = false;
      weaker.push_back (p);
    }
  for (auto &e : hidden)
    if (e.first < scopes.size ())
      scopes[e.first].casts.push_back (e.second);
  for (auto &e : back)
    if (e.first < scopes.size ())
      {
	scopes[e.first].casts.push_back (e.second);
	if (ends_outside)
	  scopes.back ().end_after.push_back (e.second.path);
	else
	  weaker.push_back (e.second.path);
      }
  if (!scopes.empty ())
    for (auto &p : weaker)
      scopes.back ().weaken_after.push_back (p);
  if (!scopes.empty () && ends_outside)
    for (auto &p : after)
      scopes.back ().end_after.push_back (p);
  /* A clone that replaced a field in the scope may not have outside it.  */
  for (size_t i = detached_fields.size (); i-- > 0;)
    if (detached_fields[i].depth > scopes.size ())
      detached_fields.erase (detached_fields.begin () + i);
}

tree
FnCtx::make_var (tree type, const char *name)
{
  tree v = build_decl (UNKNOWN_LOCATION, VAR_DECL,
		       name ? get_identifier (name) : NULL_TREE, type);
  DECL_CONTEXT (v) = fndecl;
  TREE_USED (v) = 1;
  if (type != error_mark_node && COMPLETE_TYPE_P (type))
    align_decl (v);
  if (!name)
    {
      DECL_ARTIFICIAL (v) = 1;
      DECL_IGNORED_P (v) = 1;
    }
  vars.push_back (v);
  return v;
}

LocalVar *
FnCtx::declare (const std::string &name, VType *type, tree decl,
		bool is_mut, location_t loc)
{
  LocalVar *lv = new LocalVar ();
  lv->name = name;
  lv->type = type;
  lv->decl = decl;
  lv->is_mut = is_mut;
  lv->loc = loc;
  lv->unsafe_level = unsafe_depth;
  if (scopes.empty ())
    push_scope ();
  scopes.back ().vars[name] = lv;
  /* A new variable of the name of one narrowed outside, as the `err` of
     a nested or block, is not narrowed: those casts are hidden here.  */
  for (size_t si = 0; si + 1 < scopes.size (); si++)
    {
      Scope &sc = scopes[si];
      for (auto it = sc.casts.begin (); it != sc.casts.end ();)
	{
	  const std::string &p = it->path;
	  if (p == name
	      || (p.size () > name.size ()
		  && p.compare (0, name.size (), name) == 0
		  && (p[name.size ()] == '.' || p[name.size ()] == '[')))
	    {
	      scopes.back ().hidden_casts.push_back (std::make_pair (si, *it));
	      it = sc.casts.erase (it);
	    }
	  else
	    ++it;
	}
    }
  /* A local variable of the program's code may not have the name of a
     global of its module, or with -fv-unscoped-globals, as with the
     official V compiler, of any module, as the name of a global is
     visible in every module then.  The names that the compiler declares
     itself are not checked, nor, as in C, those of translated files.  */
  if (loc != UNKNOWN_LOCATION && mod && !mod->is_vlib && name != "_"
      && name != "it" && name != "index" && name != "err"
      && !(file && file->is_translated))
    {
      static std::set<location_t> reported;
      bool shadows = flag_v_unscoped_globals ? program_declares_global (name)
					     : mod->globals.count (name) != 0;
      if (shadows && reported.insert (loc).second)
	error_at (loc, "variable %qs shadows a global variable", name.c_str ());
    }
  return lv;
}

/* The locals of FC that the code being lowered can see, the innermost of
   each name, with those of the functions around FC's anonymous function:
   what an anonymous function made here sees around it.  */

std::map<std::string, LocalVar *>
visible_locals (FnCtx &fc)
{
  std::map<std::string, LocalVar *> m = fc.outer_locals;
  for (auto &sc : fc.scopes)
    for (auto &v : sc.vars)
      if (v.second && !v.second->implicit)
	m[v.first] = v.second;
  return m;
}

/* The function that NAME calls where FC's code is: one of FC's module,
   or a public one of the builtin module, which every module calls without
   its prefix.  */

static bool
names_function (FnCtx &fc, const std::string &name, location_t *where)
{
  *where = UNKNOWN_LOCATION;
  if (fc.mod)
    {
      auto it = fc.mod->fns.find (name);
      if (it != fc.mod->fns.end () && it->second && !it->second->recv
	  && !it->second->is_c)
	{
	  if (it->second->decl)
	    *where = it->second->decl->loc;
	  return true;
	}
    }
  if (comp.builtin && fc.mod != comp.builtin)
    {
      auto it = comp.builtin->fns.find (name);
      if (it != comp.builtin->fns.end () && it->second && !it->second->recv
	  && !it->second->is_c && it->second->decl && it->second->decl->is_pub)
	{
	  *where = it->second->decl->loc;
	  return true;
	}
    }
  static const char *const intrinsics[]
    = { "copy", "eprint", "eprintln", "exit", "isnil", "panic", "print",
	"print_backtrace", "println", "recover" };
  for (const char *n : intrinsics)
    if (name == n)
      return true;
  return false;
}

static bool
in_test_file (FnCtx &fc)
{
  if (!fc.file)
    return false;
  const std::string &p = fc.file->path;
  size_t slash = p.rfind ('/');
  std::string base = slash == std::string::npos ? p : p.substr (slash + 1);
  return base.find ("_test.") != std::string::npos;
}

/* Whether -Wshadow itself is given, rather than on by default, which
   only the shadowings that the official V compiler reports are.  */

static bool
explicit_wshadow ()
{
  return warn_shadow && global_options_set.x_warn_shadow;
}

/* Check NAME, a local of the program that KIND declares at LOC, with type
   TYPE if known, against the names around it.

   As with the official V compiler, a local may not have the name of a
   local of the same function that it can see, but for a lambda's
   parameter; a `for` variable may not have the name of a constant of its
   module.  Other shadowings are -Wshadow warnings: those that the
   official compiler reports, of a constant or a function by a variable
   of `:=`, are on by default; the others, which it accepts, are only with
   -Wshadow itself, as in C, the shadowings of the locals of the functions
   around an anonymous function also with -Wshadow=local.  */

void
check_shadowing (FnCtx &fc, const std::string &name, location_t loc,
		 ShadowKind kind, VType *type)
{
  if (name.empty () || name == "_" || loc == UNKNOWN_LOCATION)
    return;
  static std::set<std::pair<location_t, std::string> > reported;
  if (!reported.insert (std::make_pair (loc, name)).second)
    return;
  const char *n = name.c_str ();
  /* As with the official compiler, builtin types do not name variables,
     parameters and loop variables.  */
  if ((kind == ShadowKind::decl || kind == ShadowKind::param
       || kind == ShadowKind::loop)
      && reserved_type_name (name))
    error_at (loc, "invalid use of reserved type %qs as a %s name", n,
	      kind == ShadowKind::decl ? "variable"
	      : kind == ShadowKind::param ? "parameter" : "loop variable");
  LocalVar *prev = fc.lookup_var (name);
  if (prev && prev->implicit)
    prev = nullptr;
  if (prev && prev->type && is_error (prev->type))
    return;
  /* Parameters with the same name are another error.  */
  if (prev && (kind == ShadowKind::param || kind == ShadowKind::receiver))
    return;
  if (prev && kind != ShadowKind::lambda)
    {
      auto_diagnostic_group d;
      bool reported_p;
      if (prev->captured)
	/* The official compiler lets an anonymous function redeclare what
	   it captures, which V's documentation does not.  */
	reported_p = stricter_rule (loc, Upstream::none,
				    "redefinition of %qs, which the anonymous "
				    "function captures", n);
      else if (kind == ShadowKind::select)
	/* The official compiler does not check the receiving declarations
	   of select, which the documentation does not except.  */
	reported_p = stricter_rule (loc, Upstream::none,
				    "redefinition of %qs", n);
      else if (flag_v_issue_compatible && prev->unsafe_level > 0
	       && fc.unsafe_depth > prev->unsafe_level)
	/* Nor that of an unsafe block in another.  */
	reported_p = false;
      else
	{
	  error_at (loc, "redefinition of %qs", n);
	  reported_p = true;
	}
      if (reported_p && prev->loc != UNKNOWN_LOCATION)
	inform (prev->loc, "previous declaration of %qs", n);
      return;
    }
  if (!prev)
    {
      /* A local of a function around this anonymous function.  */
      auto it = fc.outer_locals.find (name);
      if (it != fc.outer_locals.end ())
	prev = it->second;
    }
  if (prev)
    {
      /* A lambda's parameter, or a local of an anonymous function, which
	 V's documentation lets have the name of a local around it that
	 the function does not capture.  */
      int opt = explicit_wshadow () ? OPT_Wshadow
		: type && prev->type
		    && (type == prev->type || unalias (type) == unalias (prev->type))
		  ? OPT_Wshadow_compatible_local
		  : OPT_Wshadow_local;
      auto_diagnostic_group d;
      bool warned
	= prev->is_param
	  ? warning_at (loc, opt, "declaration of %qs shadows a parameter", n)
	  : warning_at (loc, opt,
			"declaration of %qs shadows a previous local", n);
      if (warned && prev->loc != UNKNOWN_LOCATION)
	inform (prev->loc, "shadowed declaration is here");
      return;
    }
  if (!fc.mod)
    return;
  auto ci = fc.mod->consts.find (name);
  if (ci != fc.mod->consts.end ())
    {
      location_t where = ci->second && ci->second->decl
			 ? ci->second->decl->loc : UNKNOWN_LOCATION;
      auto_diagnostic_group d;
      bool reported_p;
      if (kind == ShadowKind::loop)
	{
	  error_at (loc, "declaration of %qs shadows a constant", n);
	  reported_p = true;
	}
      else if (fc.mod->is_vlib
	       || (kind != ShadowKind::decl && !explicit_wshadow ()))
	reported_p = false;
      else
	reported_p = warning_at (loc, OPT_Wshadow,
				 "declaration of %qs shadows a constant", n);
      if (reported_p && where != UNKNOWN_LOCATION)
	inform (where, "shadowed declaration is here");
      return;
    }
  location_t where;
  if (!fc.mod->is_vlib && names_function (fc, name, &where))
    {
      /* The official compiler notes the shadowing of a function by a
	 variable of `:=`, but in test files.  */
      if ((kind != ShadowKind::decl || in_test_file (fc))
	  && !explicit_wshadow ())
	return;
      auto_diagnostic_group d;
      if (warning_at (loc, OPT_Wshadow,
		      "declaration of %qs shadows a function", n)
	  && where != UNKNOWN_LOCATION)
	inform (where, "shadowed declaration is here");
    }
}

/* As with the official V compiler, a parameter, a receiver or a variable
   that `:=` declares in FILE does not have the name of a module that FILE
   imports, or that of its own module, which is not nested, but for the
   module main that a file without a module clause is part of with the
   official compiler.  */

static void
check_import_name (FnCtx &fc, FileUnit *file, const std::string &name,
		   location_t loc)
{
  if (name.empty () || name == "_" || !fc.mod || fc.mod->is_vlib
      || loc == UNKNOWN_LOCATION)
    return;
  static std::set<location_t> reported;
  bool imported = false;
  if (file)
    {
      auto &al = file_scope (file).aliases;
      auto it = al.find (name);
      imported = it != al.end () && it->second != fc.mod;
    }
  if (imported)
    {
      if (reported.insert (loc).second)
	error_at (loc, "duplicate of an import symbol %qs", name.c_str ());
    }
  else if (name == fc.mod->name
	   && fc.mod->path.find ('.') == std::string::npos
	   && (name == "main"
	       ? !file || file->module_loc != UNKNOWN_LOCATION
	       : !file || !nested_module_file_p (file)))
    {
      if (reported.insert (loc).second)
	error_at (loc, "duplicate of a module name %qs", name.c_str ());
    }
}

LocalVar *
FnCtx::lookup_var (const std::string &name)
{
  /* A compile-time loop variable hides the variables of its name around
     the loop.  */
  auto c = ct.find (name);
  size_t hidden = c != ct.end () ? c->second.depth : 0;
  size_t depth = scopes.size ();
  for (auto it = scopes.rbegin (); it != scopes.rend (); ++it, --depth)
    {
      if (depth <= hidden)
	return nullptr;
      auto f = it->vars.find (name);
      if (f != it->vars.end ())
	return f->second;
    }
  return nullptr;
}

const std::vector<int> *
FnCtx::find_variant_set (const std::string &path)
{
  for (auto it = scopes.rbegin (); it != scopes.rend (); ++it)
    {
      auto f = it->variant_sets.find (path);
      if (f != it->variant_sets.end ())
	return &f->second;
    }
  return nullptr;
}

const SmartCast *
FnCtx::find_cast (const std::string &path)
{
  for (auto it = scopes.rbegin (); it != scopes.rend (); ++it)
    for (auto c = it->casts.rbegin (); c != it->casts.rend (); ++c)
      if (c->path == path)
	return &*c;
  return nullptr;
}

/* ---------------------------------------------------------------------
   Helpers.  */

tree
build_bool (bool b)
{
  return b ? boolean_true_node : boolean_false_node;
}

tree
size_cst (long long v)
{
  return size_int (v);
}

tree
isize_cst (long long v)
{
  return build_int_cst (v_int_type (), v);
}

tree
int_cst (VType *t, long long v)
{
  return build_int_cst (gcc_type (t), v);
}

tree
build_call_n (tree fn, int n, ...)
{
  va_list ap;
  va_start (ap, n);
  vec<tree, va_gc> *args = NULL;
  for (int i = 0; i < n; i++)
    vec_safe_push (args, va_arg (ap, tree));
  va_end (ap);
  return build_call_vec_v (fn, args);
}

/* Whether a value of type FROM may be taken for one of type TO, the same type
   under another name: every other conversion is made before.  What gets here
   otherwise was not checked, and would be read as what it is not.  */

static bool
laid_out_alike_p (tree from, tree to)
{
  tree a = TYPE_SIZE (from), b = TYPE_SIZE (to);
  if (AGGREGATE_TYPE_P (from) == AGGREGATE_TYPE_P (to)
      && (!a || !b || tree_int_cst_equal (a, b)))
    return true;
  if (!seen_error ())
    error_at (input_location, "a value of another type is used as %qT here",
	      to);
  return false;
}

tree
build_call_vec_v (tree fn, vec<tree, va_gc> *args)
{
  tree fntype = TREE_TYPE (fn);
  tree addr = fn;
  if (TREE_CODE (fn) == FUNCTION_DECL)
    {
      TREE_USED (fn) = 1;
      addr = build1 (ADDR_EXPR, build_pointer_type (fntype), fn);
    }
  else
    fntype = TREE_TYPE (fntype);
  /* Convert arguments to the parameter types.  */
  tree p = TYPE_ARG_TYPES (fntype);
  unsigned n = vec_safe_length (args);
  for (unsigned i = 0; i < n && p && TREE_VALUE (p) != void_type_node;
       i++, p = TREE_CHAIN (p))
    {
      tree a = (*args)[i];
      tree pt = TREE_VALUE (p);
      if (a != error_mark_node && TREE_TYPE (a) != pt
	  && TYPE_MAIN_VARIANT (TREE_TYPE (a)) != TYPE_MAIN_VARIANT (pt))
	{
	  if (AGGREGATE_TYPE_P (pt) || AGGREGATE_TYPE_P (TREE_TYPE (a)))
	    {
	      if (!laid_out_alike_p (TREE_TYPE (a), pt))
		return error_mark_node;
	      (*args)[i] = fold_build1 (VIEW_CONVERT_EXPR, pt, a);
	    }
	  else
	    (*args)[i] = fold_convert (pt, a);
	}
    }
  tree call = build_call_array_loc (input_location, TREE_TYPE (fntype), addr,
				    n, n ? args->address () : nullptr);
  return call;
}

tree
build_alloc (tree size, bool noscan, tree type)
{
  /* An object of a TYPE aligned beyond what allocations are, as by
     @[aligned], gets a block big enough to align it in, as with the
     official compiler; the collector keeps it by the pointer into it.  */
  unsigned HOST_WIDE_INT a = type ? wanted_align (type) : 0;
  if (a > 16)
    {
      tree raw = build_call_n (rt (noscan ? "__v_alloc_noscan"
				   : "__v_alloc"), 1,
			       fold_convert (v_int_type (),
					     size_binop (PLUS_EXPR, size,
							 size_int (a - 1))));
      tree ip = fold_convert (sizetype, raw);
      tree r = fold_build2 (BIT_AND_EXPR, sizetype,
			    fold_build2 (PLUS_EXPR, sizetype, ip,
					 size_int (a - 1)),
			    size_int (-(HOST_WIDE_INT) a));
      return fold_convert (ptr_type_node, r);
    }
  return build_call_n (rt (noscan ? "__v_alloc_noscan" : "__v_alloc"), 1,
		       fold_convert (v_int_type (), size));
}

tree
build_stmt_list (std::vector<tree> &v)
{
  tree l = alloc_stmt_list ();
  for (tree t : v)
    append_to_statement_list_force (t, &l);
  return l;
}

tree
local_label (FnCtx &fc)
{
  tree l = build_decl (UNKNOWN_LOCATION, LABEL_DECL, NULL_TREE,
		       void_type_node);
  DECL_CONTEXT (l) = fc.fndecl;
  DECL_ARTIFICIAL (l) = 1;
  return l;
}

static tree
goto_label (tree l)
{
  return build1 (GOTO_EXPR, void_type_node, l);
}

static tree
label_stmt (tree l)
{
  return build1 (LABEL_EXPR, void_type_node, l);
}

tree
build_panic (const std::string &msg, location_t loc)
{
  tree s = build_v_string (msg);
  tree call = build_call_n (rt ("__v_panic"), 1, s);
  SET_EXPR_LOCATION (call, loc);
  return call;
}

tree
build_panic_str (tree str, location_t loc)
{
  tree call = build_call_n (rt ("__v_panic"), 1, str);
  SET_EXPR_LOCATION (call, loc);
  return call;
}

std::string
loc_file (location_t loc)
{
  expanded_location x = expand_location (loc);
  return x.file ? x.file : "";
}

int
loc_line (location_t loc)
{
  return expand_location (loc).line;
}

std::string
fn_display_name (FnCtx &fc)
{
  if (!fc.fn)
    return fc.mod ? fc.mod->path + ".init" : "init";
  std::string m = fc.mod ? fc.mod->path : "main";
  if (fc.fn->recv)
    return m + "." + fc.fn->recv->name + "." + fc.fn->name;
  return m + "." + fc.fn->name;
}

/* ---------------------------------------------------------------------
   String literals.  */

tree
make_string_cst (const std::string &s)
{
  tree str = build_string (s.size () + 1, s.c_str ());
  tree elt = build_index_type (size_int (s.size ()));
  TREE_TYPE (str) = build_array_type (unsigned_char_type_node, elt);
  TREE_CONSTANT (str) = 1;
  TREE_READONLY (str) = 1;
  TREE_STATIC (str) = 1;
  return build_fold_addr_expr (str);
}

tree
build_v_string_from (tree ptr, tree len, bool is_lit)
{
  tree st = gcc_string_type ();
  vec<constructor_elt, va_gc> *v = NULL;
  tree f = TYPE_FIELDS (st);
  CONSTRUCTOR_APPEND_ELT (v, f, fold_convert (TREE_TYPE (f), ptr));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (v, f, fold_convert (TREE_TYPE (f), len));
  f = DECL_CHAIN (f);
  CONSTRUCTOR_APPEND_ELT (v, f, build_int_cst (TREE_TYPE (f), is_lit ? 1 : 0));
  tree c = build_constructor (st, v);
  if (TREE_CONSTANT (ptr) && TREE_CONSTANT (len))
    TREE_CONSTANT (c) = 1;
  return c;
}

tree
build_v_string (const std::string &s)
{
  return build_v_string_from (make_string_cst (s), isize_cst (s.size ()),
			      true);
}

tree
build_string_literal_v (const std::string &s)
{
  return build_v_string (s);
}

/* ---------------------------------------------------------------------
   Functions.  */

static std::vector<std::function<void ()> > jobs;

void
queue_job (std::function<void ()> job)
{
  jobs.push_back (job);
}

tree
new_function (const std::string &symbol, tree fntype, bool comdat,
	      bool is_public)
{
  tree decl = build_decl (UNKNOWN_LOCATION, FUNCTION_DECL,
			  get_identifier (symbol.c_str ()), fntype);
  DECL_EXTERNAL (decl) = 0;
  TREE_STATIC (decl) = 1;
  TREE_PUBLIC (decl) = is_public;
  DECL_CONTEXT (decl) = translation_unit_decl ();
  tree res = build_decl (UNKNOWN_LOCATION, RESULT_DECL, NULL_TREE,
			 TREE_TYPE (fntype));
  DECL_ARTIFICIAL (res) = 1;
  DECL_IGNORED_P (res) = 1;
  DECL_CONTEXT (res) = decl;
  DECL_RESULT (decl) = res;
  if (comdat && is_public)
    {
      DECL_COMDAT (decl) = 1;
      make_decl_one_only (decl, DECL_ASSEMBLER_NAME (decl));
    }
  return decl;
}

/* Mark every variable whose address is taken in a function body as
   addressable, so that the gimplifier keeps it in memory.  */

static tree
mark_addr_taken (tree *tp, int *walk_subtrees, void *)
{
  tree t = *tp;
  if (TREE_CODE (t) == ADDR_EXPR)
    {
      tree base = TREE_OPERAND (t, 0);
      while (handled_component_p (base))
	base = TREE_OPERAND (base, 0);
      if (VAR_P (base) || TREE_CODE (base) == PARM_DECL
	  || TREE_CODE (base) == RESULT_DECL)
	TREE_ADDRESSABLE (base) = 1;
    }
  if (TYPE_P (t))
    *walk_subtrees = 0;
  return NULL_TREE;
}

/* Volatile declarations.  V's `volatile` qualifies the declared object,
   as C's does: for a pointer, which is the common case of memory-mapped
   registers, the object pointed to.  DECL_LANG_FLAG_0 marks variables
   and fields whose pointer value points to volatile memory; other
   volatile objects are TREE_THIS_VOLATILE.  */

void
mark_volatile_decl (tree decl, VType *t)
{
  VType *u = unalias (t);
  if (u && (u->kind == TK_PTR || u->kind == TK_VOIDPTR))
    DECL_LANG_FLAG_0 (decl) = 1;
  else
    {
      TREE_THIS_VOLATILE (decl) = 1;
      if (TREE_CODE (decl) != FIELD_DECL)
	TREE_SIDE_EFFECTS (decl) = 1;
    }
}

/* Atomic variables and fields: V's `atomic` storage, whose accesses
   are volatile, as with C's _Atomic, and whose stores and changes in
   place are atomic, with GCC's __atomic builtins.  DECL_LANG_FLAG_1
   marks atomic variables and fields, and DECL_LANG_FLAG_2 the pointers
   to the heap storage of atomic variables.  */

/* Whether a value of type T may be atomic: a number, a bool, an enum, a
   pointer or a function, of 1, 2, 4 or 8 bytes.  */

bool
atomic_type_ok (VType *t)
{
  VType *u = unalias (t);
  if (!u)
    return false;
  switch (u->kind)
    {
    case TK_INT: case TK_FLOAT: case TK_BOOL: case TK_ENUM: case TK_PTR:
    case TK_VOIDPTR: case TK_FN:
      break;
    default:
      return false;
    }
  tree gt = gcc_type (u);
  if (!TYPE_SIZE_UNIT (gt) || !tree_fits_uhwi_p (TYPE_SIZE_UNIT (gt)))
    return false;
  unsigned HOST_WIDE_INT n = tree_to_uhwi (TYPE_SIZE_UNIT (gt));
  return n == 1 || n == 2 || n == 4 || n == 8;
}

/* Mark DECL, a variable or a field, as atomic storage; with HEAP, DECL
   is a pointer to the heap storage of the variable.  */

void
mark_atomic_decl (tree decl, bool heap)
{
  if (heap)
    {
      DECL_LANG_FLAG_0 (decl) = 1;
      DECL_LANG_FLAG_2 (decl) = 1;
      return;
    }
  TREE_THIS_VOLATILE (decl) = 1;
  if (TREE_CODE (decl) != FIELD_DECL)
    TREE_SIDE_EFFECTS (decl) = 1;
  DECL_LANG_FLAG_1 (decl) = 1;
}

/* Whether the reference T designates atomic storage.  */

bool
atomic_ref_p (tree t)
{
  if (VAR_P (t) || TREE_CODE (t) == PARM_DECL)
    return DECL_LANG_FLAG_1 (t);
  if (TREE_CODE (t) == COMPONENT_REF)
    return DECL_LANG_FLAG_1 (TREE_OPERAND (t, 1));
  if (TREE_CODE (t) == MEM_REF || TREE_CODE (t) == INDIRECT_REF)
    {
      tree p = TREE_OPERAND (t, 0);
      STRIP_NOPS (p);
      return (VAR_P (p) || TREE_CODE (p) == PARM_DECL)
	     && DECL_LANG_FLAG_2 (p);
    }
  return false;
}

/* The __atomic builtin BASE for values of type TYPE.  */

static tree
atomic_fn (built_in_function base, tree type)
{
  int idx = exact_log2 (tree_to_uhwi (TYPE_SIZE_UNIT (type)));
  return builtin_decl_explicit ((built_in_function) (base + idx));
}

/* The unsigned integer type of the bits of TYPE.  */

static tree
atomic_bits_type (tree type)
{
  return build_nonstandard_integer_type (tree_to_uhwi (TYPE_SIZE (type)), 1);
}

static tree
seq_cst ()
{
  return build_int_cst (integer_type_node, MEMMODEL_SEQ_CST);
}

/* Store V in the atomic storage at ADDR, of values of type TYPE.  */

tree
atomic_store (tree addr, tree type, tree v)
{
  tree it = atomic_bits_type (type);
  return build_call_expr (atomic_fn (BUILT_IN_ATOMIC_STORE_1, type), 3,
			  fold_convert (ptr_type_node, addr),
			  fold_build1 (VIEW_CONVERT_EXPR, it, v), seq_cst ());
}

/* Change the atomic storage at ADDR, of V type VT, to it OP RHS, and
   give its value before: with the builtins of +, -, &, | and ^ on
   integers, and otherwise with a loop of compare and exchange.  */

Value
atomic_update (FnCtx &fc, tree addr, VType *vt, TokKind op, Value rhs,
	       location_t loc)
{
  tree gt = gcc_type (vt);
  tree it = atomic_bits_type (gt);
  VType *u = unalias (vt);
  addr = save_to_tmp (fc, fold_convert (ptr_type_node, addr));
  built_in_function fetch = END_BUILTINS;
  if (u->kind == TK_INT)
    switch (op)
      {
      case T_PLUS: fetch = BUILT_IN_ATOMIC_FETCH_ADD_1; break;
      case T_MINUS: fetch = BUILT_IN_ATOMIC_FETCH_SUB_1; break;
      case T_AMP: fetch = BUILT_IN_ATOMIC_FETCH_AND_1; break;
      case T_PIPE: fetch = BUILT_IN_ATOMIC_FETCH_OR_1; break;
      case T_CARET: fetch = BUILT_IN_ATOMIC_FETCH_XOR_1; break;
      default: break;
      }
  if (fetch != END_BUILTINS)
    {
      Value r = convert_to (fc, rhs, vt, loc);
      if (!r.ok ())
	return r;
      tree call = build_call_expr (atomic_fn (fetch, gt), 3, addr,
				   fold_convert (it, r.t), seq_cst ());
      return Value (save_to_tmp (fc, fold_convert (gt, call)), vt);
    }
  if (rhs.t && TREE_SIDE_EFFECTS (rhs.t))
    {
      rhs.t = save_to_tmp (fc, rhs.t);
      rhs.lvalue = false;
    }
  tree old = fc.tmp (it);
  v_mark_addressable (old);
  fc.add (build2 (MODIFY_EXPR, it, old,
		  fold_convert (it, build_call_expr
				      (atomic_fn (BUILT_IN_ATOMIC_LOAD_1, gt),
				       2, addr, seq_cst ()))));
  tree top = local_label (fc);
  fc.add (build1 (LABEL_EXPR, void_type_node, top));
  Value cur (fold_build1 (VIEW_CONVERT_EXPR, gt, old), vt);
  Value nv = build_binop (fc, op, cur, rhs, loc);
  /* x >>>= n keeps the type of x, which in a translated file the value
     converts to as C has it.  */
  if (nv.ok () && op == T_USHR && !translated_code (fc))
    nv = Value (fold_convert (gcc_type (vt), nv.t), vt);
  if (nv.ok ())
    nv = convert_to (fc, nv, vt, loc);
  if (!nv.ok ())
    return nv;
  tree nb = save_to_tmp (fc, fold_build1 (VIEW_CONVERT_EXPR, it, nv.t));
  tree ok = build_call_expr (atomic_fn (BUILT_IN_ATOMIC_COMPARE_EXCHANGE_1,
					gt), 6, addr,
			     build_fold_addr_expr (old), nb,
			     boolean_false_node, seq_cst (), seq_cst ());
  fc.add (build3 (COND_EXPR, void_type_node,
		  fold_convert (boolean_type_node, ok),
		  build_empty_stmt (loc),
		  build1 (GOTO_EXPR, void_type_node, top)));
  return Value (save_to_tmp (fc, fold_build1 (VIEW_CONVERT_EXPR, gt, old)),
		vt);
}

/* Whether the pointer P points to volatile memory.  */

static bool
volatile_pointer_p (tree p)
{
  while (true)
    {
      STRIP_NOPS (p);
      if (TREE_CODE (p) == POINTER_PLUS_EXPR)
	p = TREE_OPERAND (p, 0);
      else if (TREE_CODE (p) == SAVE_EXPR)
	p = TREE_OPERAND (p, 0);
      else if (TREE_CODE (p) == COMPOUND_EXPR)
	p = TREE_OPERAND (p, 1);
      else
	break;
    }
  if (POINTER_TYPE_P (TREE_TYPE (p))
      && TYPE_VOLATILE (TREE_TYPE (TREE_TYPE (p))))
    return true;
  if ((VAR_P (p) || TREE_CODE (p) == PARM_DECL) && DECL_LANG_FLAG_0 (p))
    return true;
  if (TREE_CODE (p) == COMPONENT_REF
      && DECL_LANG_FLAG_0 (TREE_OPERAND (p, 1)))
    return true;
  return false;
}

/* Whether the reference T accesses volatile memory, marking it and the
   references it is made of as volatile accesses.  */

static bool
volatile_ref_p (tree t)
{
  bool vol = false;
  switch (TREE_CODE (t))
    {
    case MEM_REF:
    case INDIRECT_REF:
      vol = volatile_pointer_p (TREE_OPERAND (t, 0));
      break;
    case COMPONENT_REF:
      vol = TREE_THIS_VOLATILE (TREE_OPERAND (t, 1));
      /* Fall through.  */
    case ARRAY_REF:
    case ARRAY_RANGE_REF:
    case BIT_FIELD_REF:
    case REALPART_EXPR:
    case IMAGPART_EXPR:
    case VIEW_CONVERT_EXPR:
      vol |= volatile_ref_p (TREE_OPERAND (t, 0));
      break;
    default:
      break;
    }
  if (vol)
    {
      TREE_THIS_VOLATILE (t) = 1;
      TREE_SIDE_EFFECTS (t) = 1;
    }
  return vol || TREE_THIS_VOLATILE (t);
}

static tree
mark_volatile_refs (tree *tp, int *walk_subtrees, void *)
{
  tree t = *tp;
  if (TYPE_P (t))
    *walk_subtrees = 0;
  else if (REFERENCE_CLASS_P (t))
    volatile_ref_p (t);
  return NULL_TREE;
}

void
finish_function (tree fndecl, tree body, std::vector<tree> &vars)
{
  walk_tree_without_duplicates (&body, mark_addr_taken, NULL);
  walk_tree_without_duplicates (&body, mark_volatile_refs, NULL);
  tree chain = NULL_TREE;
  for (auto it = vars.rbegin (); it != vars.rend (); ++it)
    {
      DECL_CHAIN (*it) = chain;
      chain = *it;
    }
  tree block = make_node (BLOCK);
  BLOCK_VARS (block) = chain;
  BLOCK_SUPERCONTEXT (block) = fndecl;
  tree bind = build3 (BIND_EXPR, void_type_node, chain, body, block);
  TREE_SIDE_EFFECTS (bind) = 1;
  DECL_INITIAL (fndecl) = block;
  DECL_SAVED_TREE (fndecl) = bind;
  if (!DECL_STRUCT_FUNCTION (fndecl))
    allocate_struct_function (fndecl, false);
  current_function_decl = fndecl;
  cgraph_node::finalize_function (fndecl, true);
  current_function_decl = NULL_TREE;
  set_cfun (NULL);
}

/* Build the GCC function type of F.  */

static tree
fn_gcc_type (FnInfo *f)
{
  resolve_fn (f);
  std::vector<tree> ps;
  if (f->recv && !f->is_static_method)
    {
      tree rt_ = gcc_type (f->recv);
      if (f->recv_ptr)
	rt_ = build_pointer_type (rt_);
      if (f->recv_shared)
	rt_ = gcc_type (shared_of (f->recv));
      ps.push_back (rt_);
    }
  for (size_t i = 0; i < f->params.size (); i++)
    {
      tree pt = gcc_type (f->params[i]);
      if (f->param_mut[i])
	{
	  if (f->decl && i < f->decl->sig.params.size ()
	      && f->decl->sig.params[i].is_shared)
	    pt = gcc_type (shared_of (f->params[i]));
	  else
	    pt = build_pointer_type (pt);
	}
      ps.push_back (pt);
    }
  tree args = NULL_TREE;
  for (size_t i = ps.size (); i-- > 0;)
    args = tree_cons (NULL_TREE, ps[i], args);
  tree ret = gcc_type (f->ret);
  /* A C function that a V declaration says returns int returns a C int,
     as the C headers the declaration is written from say, which the call
     widens to V's int; libv's run time (__v_...) returns V's int.  */
  if (f->is_c && !f->emit_body && f->ret == bt.int_
      && f->symbol.compare (0, 4, "__v_") != 0)
    ret = integer_type_node;
  if (f->c_variadic)
    return build_function_type (ret, args);
  return build_function_type (ret, chainon (args, void_list_node));
}

/* V names of the functions, by assembler name, for diagnostics.  Keyed
   by string so that no tree is kept alive or outlived.  */
static std::map<std::string, std::string> display_names;

const char *
v_display_name (const char *symbol)
{
  auto it = display_names.find (symbol);
  return it == display_names.end () ? NULL : it->second.c_str ();
}

static void
record_display_name (FnInfo *f)
{
  if (f->is_c || f->symbol.empty ())
    return;
  std::string n;
  if (f->mod && !f->mod->name.empty ())
    n = f->mod->name + ".";
  if (f->recv)
    {
      std::string t = type_name (f->recv);
      /* Imported receiver types already carry their module.  */
      if (t.find ('.') != std::string::npos)
	n = "";
      n += t + ".";
    }
  n += f->name;
  display_names[f->symbol] = n;
}

tree
get_fn_decl (FnInfo *f)
{
  if (f->fndecl)
    return f->fndecl;
  record_display_name (f);
  if (f->is_c && !f->emit_body)
    {
      /* C functions GCC knows as builtins (sqrt, popcount...).  */
      auto it = c_builtins.find (f->symbol);
      if (it != c_builtins.end ())
	return f->fndecl = it->second;
    }
  tree fntype = fn_gcc_type (f);
  tree decl;
  if (f->emit_body)
    decl = new_function (f->symbol, fntype, f->is_comdat);
  else
    {
      decl = build_decl (UNKNOWN_LOCATION, FUNCTION_DECL,
			 get_identifier (f->symbol.c_str ()), fntype);
      DECL_EXTERNAL (decl) = 1;
      TREE_PUBLIC (decl) = 1;
      DECL_CONTEXT (decl) = translation_unit_decl ();
    }
  if (f->noreturn)
    {
      TREE_THIS_VOLATILE (decl) = 1;
      TREE_SIDE_EFFECTS (decl) = 1;
    }
  if (f->decl)
    {
      const Attrs &a = f->decl->attrs;
      if (find_attr (a, "inline"))
	DECL_DECLARED_INLINE_P (decl) = 1;
      if (find_attr (a, "noinline"))
	DECL_UNINLINABLE (decl) = 1;
      if (find_attr (a, "weak"))
	DECL_WEAK (decl) = 1;
      if (find_attr (a, "cold"))
	DECL_ATTRIBUTES (decl)
	  = tree_cons (get_identifier ("cold"), NULL_TREE,
		       DECL_ATTRIBUTES (decl));
      if (find_attr (a, "_constructor"))
	DECL_STATIC_CONSTRUCTOR (decl) = 1;
      if (find_attr (a, "_destructor"))
	DECL_STATIC_DESTRUCTOR (decl) = 1;
      if (find_attr (a, "_naked") || find_attr (a, "naked"))
	DECL_ATTRIBUTES (decl)
	  = tree_cons (get_identifier ("naked"), NULL_TREE,
		       DECL_ATTRIBUTES (decl));
      if (const Attr *sec = find_attr (a, "section"))
	{
	  if (!find_attr (a, "unsafe") && f->mod && f->mod->is_current)
	    check_section_name (sec->arg, true, f->decl->loc);
	  set_decl_section_name (decl, sec->arg.c_str ());
	}
      DECL_SOURCE_LOCATION (decl) = f->decl->loc;
    }
  f->fndecl = decl;
  if (f->emit_body && !f->body_emitted)
    {
      bool queued = false;
      for (auto *p : comp.pending_bodies)
	if (p == f)
	  queued = true;
      if (!queued)
	comp.pending_bodies.push_back (f);
    }
  return decl;
}

/* Collect the names whose address is taken with `&name` in a block, so
   that those locals can be allocated on the heap.  */

static tree mark_unwinding (FnCtx &fc, tree rest);
static void collect_addr_taken_expr (Expr *e, std::set<std::string> &out);

static void
collect_addr_taken_block (Block *b, std::set<std::string> &out);

/* Whether the call E looks like a conversion, of one value to a type that
   is named by its callee.  */

static bool
conversion_like_p (Expr *e)
{
  if (e->kind != E_CALL || e->args.size () != 1 || !e->a)
    return false;
  Expr *c = strip_parens (e->a);
  if (c->kind == E_TYPE)
    return true;
  if (c->kind != E_IDENT && c->kind != E_SELECTOR)
    return false;
  return (c->kind == E_IDENT && is_builtin_type_name (c->name))
	 || (!c->name.empty () && ISUPPER (c->name[0]));
}

/* What is left of the place X without its selectors and indexes, which are
   added in front of PATH: "\x02.f" for a field F, "\x02[" for an element,
   "\x02?" for the value of a sum.  */

static Expr *
strip_place (Expr *x, std::string &path)
{
  while (x && (x->kind == E_INDEX || x->kind == E_SELECTOR
	       || x->kind == E_PAREN || x->kind == E_AS))
    {
      if (x->kind == E_INDEX)
	path = "\x02[" + path;
      else if (x->kind == E_SELECTOR)
	path = "\x02." + x->name + path;
      else if (x->kind == E_AS)
	path = "\x02?" + path;
      x = x->a;
    }
  return x;
}

/* The variable whose element or field V, `&a[i]` or `&a.f`, maybe in
   unsafe code, refers to, or null; or the variable of a sum that V,
   `&(a as T)`, refers to the value of, or a part of it.  Also where V
   casts the address to an integer or the like, which, as V's
   documentation has it, keeps the storage.  With PATH, which part.  */

static Expr *
part_address_root (Expr *v, std::string *path = nullptr)
{
  while (v && (v->kind == E_PAREN || conversion_like_p (v)
	       || (v->kind == E_UNSAFE && v->block
		   && v->block->stmts.size () == 1
		   && v->block->stmts[0]->kind == S_EXPR)))
    v = v->kind == E_PAREN ? v->a : v->kind == E_CALL ? v->args[0]
	: v->block->stmts[0]->expr;
  if (!v || v->kind != E_PREFIX || v->op != T_AMP || !v->a)
    return nullptr;
  Expr *x = strip_parens (v->a);
  if (x->kind != E_INDEX && x->kind != E_SELECTOR && x->kind != E_AS)
    return nullptr;
  std::string p;
  x = strip_place (x, p);
  if (path)
    *path = p;
  return x && x->kind == E_IDENT && x->targs.empty () ? x : nullptr;
}

/* The entry for the part PATH of the variable NAME among the names of
   those that live on the heap (see is_heap_local).  */

static std::string
part_entry (const std::string &name, const std::string &path)
{
  return "\x01part " + name + path;
}

/* Whether OUT, names of variables that live on the heap, has NAME, or a part
   of it.  */

static bool
mentions_heap_name (const std::set<std::string> &out, const std::string &name)
{
  if (out.count (name))
    return true;
  std::string p = part_entry (name, "\x02");
  auto it = out.lower_bound (p);
  return it != out.end () && it->compare (0, p.size (), p) == 0;
}

/* Whether the part PATH (see strip_place) of a variable of type T is in the
   storage of the variable, rather than in a buffer or an object that it
   refers to.  */

static bool
part_in_storage (VType *t, const std::string &path)
{
  size_t i = 0;
  while (i < path.size ())
    {
      size_t e = path.find ('\x02', i + 1);
      std::string c = path.substr (i + 1, e == std::string::npos ? e
					   : e - i - 1);
      i = e == std::string::npos ? path.size () : e;
      VType *u = t ? unalias (t) : nullptr;
      if (!u || c.empty ())
	return true;
      if (u->kind == TK_PTR)
	return false;
      if (c[0] == '[')
	{
	  if (u->kind == TK_ARRAY || u->kind == TK_MAP || u->kind == TK_STRING)
	    return false;
	  if (u->kind != TK_FIXED)
	    return true;
	  t = u->elem;
	}
      else if (c[0] == '.' && u->kind == TK_STRUCT)
	{
	  std::function<VType *(VType *, int)> field
	    = [&] (VType *s, int depth) -> VType * {
		resolve_struct (s);
		for (auto &fi : s->st->fields)
		  if (fi.name == c.substr (1))
		    return fi.type;
		for (auto &fi : s->st->fields)
		  if (fi.is_embed && depth < 8
		      && unalias (fi.type)->kind == TK_STRUCT)
		    if (VType *f = field (unalias (fi.type), depth + 1))
		      return f;
		return nullptr;
	      };
	  t = field (u, 0);
	}
      else
	return true;
    }
  return true;
}

/* As with the official compiler, a variable an address into which is
   stored, appended to an array, assigned to anything but a variable,
   returned, or put in a literal, lives on the heap.  */

static void
note_stored_part (Expr *v, std::set<std::string> &out)
{
  if (!v)
    return;
  std::string path;
  if (Expr *r = part_address_root (v, &path))
    {
      out.insert (part_entry (r->name, path));
      return;
    }
  /* What the last statements of blocks and branches give.  */
  auto tail = [&] (Block *b) {
    if (b && !b->stmts.empty () && b->stmts.back ()->kind == S_EXPR)
      note_stored_part (b->stmts.back ()->expr, out);
  };
  switch (v->kind)
    {
    case E_PAREN:
      note_stored_part (v->a, out);
      break;
    case E_UNSAFE:
      tail (v->block);
      break;
    case E_OR:
      note_stored_part (v->a, out);
      tail (v->block);
      break;
    case E_IF:
      for (auto &br : v->ifs)
	tail (br.body);
      break;
    case E_MATCH:
      for (auto &br : v->matches)
	tail (br.body);
      break;
    default:
      break;
    }
}

static void
collect_addr_taken_stmt (Stmt *s, std::set<std::string> &out)
{
  if (!s)
    return;
  if (s->kind == S_RETURN)
    {
      for (auto *e : s->lhs)
	note_stored_part (e, out);
      for (auto *e : s->rhs)
	note_stored_part (e, out);
    }
  if (s->kind == S_ASSIGN)
    for (size_t i = 0; i < s->lhs.size () && i < s->rhs.size (); i++)
      if (strip_parens (s->lhs[i])->kind != E_IDENT)
	note_stored_part (s->rhs[i], out);
  for (auto *e : s->lhs)
    collect_addr_taken_expr (e, out);
  for (auto *e : s->rhs)
    collect_addr_taken_expr (e, out);
  collect_addr_taken_expr (s->expr, out);
  collect_addr_taken_expr (s->msg, out);
  collect_addr_taken_stmt (s->init, out);
  collect_addr_taken_stmt (s->post, out);
  collect_addr_taken_stmt (s->else_stmt, out);
  collect_addr_taken_block (s->body, out);
  /* The variable of `for mut x in a` is an element of A, so where its
     address is taken, what A is a part of lives on the heap, if the
     elements are in it (see is_heap_local).  */
  if (s->kind == S_FOR_IN && s->val_mut
      && (mentions_heap_name (out, s->val_var)
	  || out.count ("\x01in " + s->val_var)))
    {
      Expr *x = s->expr;
      while (x && (x->kind == E_INDEX || x->kind == E_SELECTOR
		   || x->kind == E_PAREN))
	x = x->a;
      if (x && x->kind == E_IDENT && x->targs.empty ())
	out.insert ("\x01in " + x->name);
    }
}

static void
collect_addr_taken_block (Block *b, std::set<std::string> &out)
{
  if (!b)
    return;
  for (auto *s : b->stmts)
    collect_addr_taken_stmt (s, out);
}

/* Whether a `for ... in` statement in block B binds NAME, as its key or
   its value.  */

static bool
binds_for_in (Block *b, const std::string &name)
{
  bool found = false;
  std::function<void (Expr *)> ex;
  std::function<void (Stmt *)> st;
  std::function<void (Block *)> bl = [&] (Block *b) {
    if (b)
      for (auto *x : b->stmts)
	st (x);
  };
  ex = [&] (Expr *e) {
    if (!e || found)
      return;
    if (e->kind == E_FN_LIT && e->fn)
      bl (e->fn->body);
    ex (e->a);
    ex (e->b);
    ex (e->c);
    for (auto *x : e->args)
      ex (x);
    for (auto &br : e->ifs)
      {
	ex (br.cond);
	bl (br.body);
      }
    for (auto &mb : e->matches)
      bl (mb.body);
    for (auto &sb : e->selects)
      {
	st (sb.stmt);
	bl (sb.body);
      }
    bl (e->block);
  };
  st = [&] (Stmt *x) {
    if (!x || found)
      return;
    if (x->kind == S_FOR_IN && (x->key_var == name || x->val_var == name))
      found = true;
    for (auto *e : x->lhs)
      ex (e);
    for (auto *e : x->rhs)
      ex (e);
    ex (x->expr);
    st (x->init);
    st (x->post);
    st (x->else_stmt);
    bl (x->body);
  };
  bl (b);
  return found;
}

/* Whether NAME is the name of a method with a `mut` receiver in the
   program, and with NO_FIELD, of no field of a struct, which `x.name`
   would read.  */

static bool
mut_method_name_p (const std::string &name, bool no_field = true)
{
  static std::set<std::string> names, fields;
  static size_t indexed = (size_t) -1;
  size_t n = 0;
  for (Module *m : comp.module_order)
    n += m->types.size () + m->all_fns.size ();
  if (n != indexed)
    {
      names.clear ();
      fields.clear ();
      for (Module *m : comp.module_order)
	{
	  /* The methods of generic structs are those of their instances,
	     which no module lists, but all of them are its functions.  */
	  for (FnInfo *f : m->all_fns)
	    if (f && f->recv && f->decl && f->decl->receiver.is_mut)
	      names.insert (plain_name (f->decl->name));
	  for (auto &kv : m->types)
	    if (kv.second && kv.second->kind == TK_STRUCT && kv.second->st
		&& !kv.second->is_generic_template)
	      {
		resolve_struct (kv.second);
		for (auto &f : kv.second->st->fields)
		  fields.insert (f.name);
	      }
	}
      indexed = n;
    }
  return names.count (plain_name (name)) > 0
	 && (!no_field || !fields.count (name));
}

/* The method values of a `mut` receiver that refer to the variable that
   they are taken of rather than to a copy of it, as with the official
   compiler: those of `v.method`, or of a field of v, given directly as
   arguments, or that a local `x := v.method` only calls, and the other
   method values of such a variable.  */
std::set<Expr *> bound_mut_ref_sites;

/* Find those in the body of F, adding the local variables that they are
   taken of to HEAP, which then live on the heap; a `mut` parameter
   refers to its variable already.  */

static void
collect_bound_mut_refs (FnInfo *f, std::set<std::string> &heap)
{
  Block *body = f->decl->body;
  std::set<std::string> params;
  for (const Param &pd : f->decl->sig.params)
    params.insert (pd.name);
  if (f->recv)
    params.insert (f->decl->receiver.name);
  struct Site
  {
    std::string var;
    Expr *sel;
    std::string root;
  };
  /* `x := v.m`, `v.m` as an argument, and every method value.  */
  std::vector<Site> decls, args, all;
  std::map<std::string, int> uses, calls;
  std::set<std::string> captured;
  std::function<void (Expr *)> ex;
  std::function<void (Stmt *)> st;
  std::function<void (Block *)> bl = [&] (Block *b) {
    if (b)
      for (auto *x : b->stmts)
	st (x);
  };
  auto method_value = [] (Expr *e, std::string *root_name) {
    if (!e || e->kind != E_SELECTOR || !e->a
	|| !mut_method_name_p (e->name, false))
      return false;
    Expr *root = e->a;
    while (root && (root->kind == E_SELECTOR || root->kind == E_PAREN))
      root = root->a;
    if (!root || root->kind != E_IDENT)
      return false;
    *root_name = root->name;
    return true;
  };
  ex = [&] (Expr *e) {
    if (!e)
      return;
    std::string rn;
    if (e->kind == E_IDENT)
      uses[e->name]++;
    if (e->kind == E_CALL && e->a && e->a->kind == E_IDENT)
      calls[e->a->name]++;
    if (e->kind == E_CALL)
      for (Expr *a : e->args)
	if (method_value (strip_parens (a), &rn))
	  args.push_back ({ "", strip_parens (a), rn });
    if (method_value (e, &rn))
      all.push_back ({ "", e, rn });
    if (e->kind == E_FN_LIT && e->fn)
      {
	for (auto &c : e->fn->captures)
	  captured.insert (c.name);
	bl (e->fn->body);
      }
    /* The method of a call is no method value.  */
    if (e->kind == E_CALL && e->a && e->a->kind == E_SELECTOR)
      ex (e->a->a);
    else
      ex (e->a);
    ex (e->b);
    ex (e->c);
    for (auto *x : e->args)
      ex (x);
    for (auto *x : e->rargs)
      ex (x);
    for (auto &br : e->ifs)
      {
	ex (br.cond);
	bl (br.body);
      }
    for (auto &mb : e->matches)
      {
	for (auto *p : mb.patterns)
	  ex (p);
	bl (mb.body);
      }
    for (auto &sb : e->selects)
      {
	st (sb.stmt);
	bl (sb.body);
      }
    bl (e->block);
  };
  st = [&] (Stmt *x) {
    if (!x)
      return;
    if (x->kind == S_DECL && x->lhs.size () == 1 && x->rhs.size () == 1
	&& x->lhs[0] && x->lhs[0]->kind == E_IDENT)
      {
	Expr *r = strip_parens (x->rhs[0]);
	if (r && r->kind == E_UNSAFE && r->block
	    && r->block->stmts.size () == 1
	    && r->block->stmts[0]->kind == S_EXPR)
	  r = strip_parens (r->block->stmts[0]->expr);
	std::string rn;
	if (method_value (r, &rn))
	  decls.push_back ({ x->lhs[0]->name, r, rn });
      }
    for (auto *y : x->lhs)
      if (!(x->kind == S_DECL && y && y->kind == E_IDENT))
	ex (y);
    for (auto *y : x->rhs)
      ex (y);
    ex (x->expr);
    ex (x->msg);
    st (x->init);
    st (x->post);
    bl (x->body);
    st (x->else_stmt);
  };
  bl (body);
  /* As with the official compiler, a method value given directly as an
     argument, or that a local only calls, refers to its variable, which
     then lives on the heap; so do the other method values of that
     variable.  The others refer to a copy of it.  */
  std::set<std::string> roots;
  for (const Site &site : decls)
    if (uses[site.var] > 0 && uses[site.var] == calls[site.var]
	&& !captured.count (site.var))
      roots.insert (site.root);
  for (const Site &site : args)
    roots.insert (site.root);
  for (const Site &site : all)
    if (roots.count (site.root))
      {
	if (!params.count (site.root))
	  heap.insert (site.root);
	bound_mut_ref_sites.insert (site.sel);
      }
}

Expr *
array_header_cast_arg (Expr *e)
{
  if (!e || e->kind != E_PREFIX || e->op != T_AMP || !e->a)
    return nullptr;
  Expr *c = e->a;
  if (c->kind != E_CALL || c->args.size () != 1 || !c->a
      || c->a->kind != E_TYPE || !c->a->type || c->a->type->kind != TR_ARRAY)
    return nullptr;
  return c->args[0];
}

static void
collect_addr_taken_expr (Expr *e, std::set<std::string> &out)
{
  if (!e)
    return;
  if (e->kind == E_PREFIX && e->op == T_AMP && e->a)
    {
      Expr *x = e->a;
      if (Expr *ha = array_header_cast_arg (e))
	x = ha;
      while (x && (x->kind == E_PAREN))
	x = x->a;
      if (x && x->kind == E_IDENT && x->targs.empty ())
	out.insert (x->name);
    }
  if (e->kind == E_INFIX && e->op == T_SHL)
    note_stored_part (e->b, out);
  /* What closures capture with `mut` (see is_heap_local).  */
  if (e->kind == E_FN_LIT && e->fn)
    for (const Capture &c : e->fn->captures)
      if (c.is_mut)
	out.insert ("\x01mut " + c.name);
  if (e->kind == E_STRUCT_INIT || e->kind == E_ARRAY_LIT
      || e->kind == E_MAP_LIT)
    {
      for (auto *x : e->args)
	note_stored_part (x, out);
      for (auto *x : e->rargs)
	note_stored_part (x, out);
    }
  collect_addr_taken_expr (e->a, out);
  collect_addr_taken_expr (e->b, out);
  collect_addr_taken_expr (e->c, out);
  for (auto *x : e->args)
    collect_addr_taken_expr (x, out);
  for (auto *x : e->rargs)
    collect_addr_taken_expr (x, out);
  collect_addr_taken_block (e->block, out);
  for (auto &br : e->ifs)
    {
      collect_addr_taken_expr (br.cond, out);
      collect_addr_taken_block (br.body, out);
    }
  for (auto &br : e->matches)
    {
      for (auto *p : br.patterns)
	collect_addr_taken_expr (p, out);
      collect_addr_taken_block (br.body, out);
    }
  for (auto &br : e->selects)
    {
      collect_addr_taken_stmt (br.stmt, out);
      collect_addr_taken_block (br.body, out);
    }
  /* Anonymous functions have their own locals; captured variables are
     copied, so they do not escape through the closure.  */
}

/* Whether E uses the local NAME, which holds the address of a part of
   another variable, otherwise than through it, as `*p`, `p.f` or `p[i]`
   do, or to compare it: returning it, storing it, giving it to a call or
   as the receiver of a method, capturing it, or taking the address of
   what it refers to.  SAFE: E is in such a position itself.  */

static bool
ref_local_escapes (Expr *e, const std::string &name, bool safe = false);

static bool
ref_local_escapes_block (Block *b, const std::string &name);

static bool
ref_local_escapes_stmt (Stmt *s, const std::string &name)
{
  if (!s)
    return false;
  for (auto *l : s->lhs)
    {
      Expr *x = strip_parens (l);
      /* Assigned to, or a part of what it refers to is.  */
      if (x->kind == E_IDENT)
	continue;
      if (ref_local_escapes (x, name, true))
	return true;
    }
  for (auto *r : s->rhs)
    if (ref_local_escapes (r, name))
      return true;
  return ref_local_escapes (s->expr, name)
	 || ref_local_escapes (s->msg, name)
	 || ref_local_escapes_stmt (s->init, name)
	 || ref_local_escapes_stmt (s->post, name)
	 || ref_local_escapes_stmt (s->else_stmt, name)
	 || ref_local_escapes_block (s->body, name);
}

static bool
ref_local_escapes_block (Block *b, const std::string &name)
{
  if (b)
    for (auto *s : b->stmts)
      if (ref_local_escapes_stmt (s, name))
	return true;
  return false;
}

static bool
ref_local_escapes (Expr *e, const std::string &name, bool safe)
{
  if (!e)
    return false;
  switch (e->kind)
    {
    case E_IDENT:
      return e->name == name && !safe;
    case E_PAREN:
      return ref_local_escapes (e->a, name, safe);
    case E_SELECTOR:
      return ref_local_escapes (e->a, name, true);
    case E_INDEX:
      return ref_local_escapes (e->a, name, true)
	     || ref_local_escapes (e->b, name);
    case E_PREFIX:
      if (e->op == T_STAR)
	return ref_local_escapes (e->a, name, true);
      if (e->op == T_AMP)
	{
	  Expr *r = e->a;
	  while (r && (r->kind == E_PAREN || r->kind == E_SELECTOR
		       || r->kind == E_INDEX || r->kind == E_PREFIX))
	    r = r->a;
	  if (r && r->kind == E_IDENT && r->name == name)
	    return true;
	}
      break;
    case E_INFIX:
      if (e->op == T_EQ || e->op == T_NE)
	return ref_local_escapes (e->a, name, true)
	       || ref_local_escapes (e->b, name, true);
      break;
    case E_CALL:
      if (e->a && e->a->kind == E_SELECTOR && e->a->a)
	{
	  Expr *r = strip_parens (e->a->a);
	  if (r->kind == E_IDENT && r->name == name)
	    return true;
	}
      break;
    case E_FN_LIT:
      if (e->fn)
	for (auto &c : e->fn->captures)
	  if (c.name == name)
	    return true;
      return false;
    default:
      break;
    }
  if (ref_local_escapes (e->a, name) || ref_local_escapes (e->b, name)
      || ref_local_escapes (e->c, name)
      || ref_local_escapes_block (e->block, name))
    return true;
  for (auto *x : e->args)
    if (ref_local_escapes (x, name))
      return true;
  for (auto *x : e->rargs)
    if (ref_local_escapes (x, name))
      return true;
  for (auto &br : e->ifs)
    if (ref_local_escapes (br.cond, name)
	|| ref_local_escapes_block (br.body, name))
      return true;
  for (auto &br : e->matches)
    if (ref_local_escapes_block (br.body, name))
      return true;
  for (auto &br : e->selects)
    if (ref_local_escapes_stmt (br.stmt, name)
	|| ref_local_escapes_block (br.body, name))
      return true;
  return false;
}

/* The locals of block B, by name, that are given the address of a part of
   another variable, `p := &x.f` or `p = &x[i]`, with those variables.  */

static void
collect_part_aliases (Block *b,
		      std::map<std::string, std::set<std::string> > &out)
{
  std::function<void (Expr *)> ex;
  std::function<void (Stmt *)> st;
  std::function<void (Block *)> bl = [&] (Block *b) {
    if (b)
      for (auto *x : b->stmts)
	st (x);
  };
  ex = [&] (Expr *e) {
    if (!e)
      return;
    ex (e->a);
    ex (e->b);
    ex (e->c);
    for (auto *x : e->args)
      ex (x);
    for (auto *x : e->rargs)
      ex (x);
    bl (e->block);
    for (auto &br : e->ifs)
      {
	ex (br.cond);
	bl (br.body);
      }
    for (auto &br : e->matches)
      bl (br.body);
    for (auto &br : e->selects)
      {
	st (br.stmt);
	bl (br.body);
      }
  };
  st = [&] (Stmt *s) {
    if (!s)
      return;
    if (s->kind == S_DECL || s->kind == S_ASSIGN)
      for (size_t i = 0; i < s->lhs.size () && i < s->rhs.size (); i++)
	{
	  Expr *l = strip_parens (s->lhs[i]);
	  if (l->kind == E_IDENT)
	    {
	      std::string path;
	      if (Expr *r = part_address_root (s->rhs[i], &path))
		out[l->name].insert (part_entry (r->name, path));
	    }
	}
    for (auto *e : s->lhs)
      ex (e);
    for (auto *e : s->rhs)
      ex (e);
    ex (s->expr);
    st (s->init);
    st (s->post);
    st (s->else_stmt);
    bl (s->body);
  };
  bl (b);
}

/* As with the official compiler, a variable the address of a part of
   which a local holds that is used otherwise than through it lives on the
   heap: returned or stored, the local would outlive it.  */

static void
collect_escaping_part_aliases (Block *body, std::set<std::string> &heap)
{
  std::map<std::string, std::set<std::string> > aliases;
  collect_part_aliases (body, aliases);
  for (auto &a : aliases)
    if (ref_local_escapes_block (body, a.first))
      for (auto &v : a.second)
	heap.insert (v);
}

/* ---------------------------------------------------------------------
   Borrowed locals.  V passes a local by reference, without `&`, to a `mut`
   parameter, to a reference parameter, and to the `mut` or reference
   receiver of a method.  If the callee may keep that reference beyond the
   call, storing it elsewhere than in its own locals, or return it, the
   local lives on the heap, as one whose address `&` takes does.  The
   analysis is by name, before lowering, and errs on the side of the
   heap.  */

/* The methods of the program by name, static ones included, for calls
   whose receiver's type is not known before lowering.  */

static const std::vector<FnInfo *> &
methods_named (const std::string &name)
{
  static std::map<std::string, std::vector<FnInfo *> > index;
  static size_t indexed_fns = (size_t) -1;
  size_t n = 0;
  for (Module *m : comp.module_order)
    n += m->all_fns.size ();
  if (n != indexed_fns)
    {
      index.clear ();
      for (Module *m : comp.module_order)
	for (FnInfo *f : m->all_fns)
	  if (f->decl && (f->decl->is_method || f->is_static_method)
	      && !f->generic_of)
	    index[plain_name (f->name)].push_back (f);
      indexed_fns = n;
    }
  static const std::vector<FnInfo *> none;
  auto it = index.find (plain_name (name));
  return it == index.end () ? none : it->second;
}

/* The types of the fields of function type of the structs of the
   program, by name: a call of one looks like a method call.  */

static const std::map<std::string, std::vector<VType *> > &
fn_field_types ()
{
  static std::map<std::string, std::vector<VType *> > types;
  static size_t indexed_types = (size_t) -1;
  size_t n = 0;
  for (Module *m : comp.module_order)
    n += m->types.size ();
  if (n != indexed_types)
    {
      types.clear ();
      std::vector<VType *> structs;
      for (Module *m : comp.module_order)
	for (auto &kv : m->types)
	  if (kv.second && kv.second->kind == TK_STRUCT && kv.second->st
	      && !kv.second->is_generic_template)
	    structs.push_back (kv.second);
      /* Structs are resolved when they are needed: resolve them all.  */
      for (VType *t : structs)
	{
	  resolve_struct (t);
	  for (auto &fi : t->st->fields)
	    if (fi.type && unalias (fi.type)->kind == TK_FN)
	      types[fi.name].push_back (fi.type);
	}
      indexed_types = n;
    }
  return types;
}

/* The types of the methods that interfaces declare, by name.  Types of
   modules that are not known when a module is compiled may implement these,
   so that nothing tells what they do with their arguments.  */

static const std::map<std::string, std::vector<VType *> > &
iface_method_types ()
{
  static std::map<std::string, std::vector<VType *> > types;
  static size_t indexed_types = (size_t) -1;
  size_t n = 0;
  for (Module *m : comp.module_order)
    n += m->types.size ();
  if (n != indexed_types)
    {
      types.clear ();
      std::vector<VType *> ifaces;
      for (Module *m : comp.module_order)
	for (auto &kv : m->types)
	  if (kv.second && kv.second->kind == TK_IFACE && kv.second->iface)
	    ifaces.push_back (kv.second);
      for (VType *t : ifaces)
	{
	  if (!t->is_generic_template)
	    resolve_iface (t);
	  for (const IfaceMethod &im : t->iface->methods)
	    types[plain_name (im.name)].push_back
	      (fn_type (im.params, im.param_mut,
					       im.ret ? im.ret : bt.void_,
					       im.variadic, false));
	}
      indexed_types = n;
    }
  return types;
}

/* Whether a function of type FT may take its argument IDX by reference,
   and with SLOT, as a `mut p &T` parameter, which takes the storage of a
   reference.  */

static bool
fn_type_by_ref (VType *ft, size_t idx, bool slot = false)
{
  ft = ft ? unalias (ft) : nullptr;
  if (!ft || ft->kind != TK_FN)
    return true;
  size_t i = idx;
  if (i >= ft->params.size ())
    {
      if (!ft->variadic || ft->params.empty ())
	return false;
      i = ft->params.size () - 1;
    }
  bool mut = i < ft->param_mut.size () && ft->param_mut[i];
  VType *p = ft->params[i] ? unalias (ft->params[i]) : nullptr;
  if (p && ft->variadic && i == ft->params.size () - 1 && p->elem)
    p = unalias (p->elem);
  bool ptr = !p || p->kind == TK_PTR || p->kind == TK_GENERIC;
  return slot ? mut && ptr : mut || ptr;
}

/* Whether the parameter P of a function is passed by reference.  */

static bool
param_by_ref (const Param &p)
{
  return p.is_mut || (p.type && p.type->kind == TR_PTR);
}

/* Whether the name of the parameter P, passed by reference, denotes the
   value that it refers to, as that of `mut p T` does, rather than the
   reference, as that of `p &T` does.  */

/* Whether the parameter IDX of F, -1 for the receiver, borrows what is
   passed to it by reference: one passed by reference, and a voidptr of
   a V function, which, as with the official compiler, takes a variable
   by its address.  */

static bool
param_borrows (FnInfo *f, const Param &p, int idx)
{
  if (param_by_ref (p))
    return true;
  /* An option of a reference takes a value by reference too.  */
  if (p.type && p.type->kind == TR_OPTION && p.type->elem
      && p.type->elem->kind == TR_PTR && !f->is_c)
    return true;
  if (f->is_c)
    return false;
  VType *pt = idx < 0 ? f->recv
	      : f->variadic && !f->params.empty () && f->params.back ()
		&& (size_t) idx + 1 >= f->params.size ()
	      ? f->params.back ()->elem
	      : (size_t) idx < f->params.size () ? f->params[idx] : nullptr;
  if (!pt)
    return false;
  /* References and options of them under an alias.  */
  VType *u = unalias (pt);
  if (u->kind == TK_OPTION && u->elem)
    u = unalias (u->elem);
  if (u->kind == TK_PTR)
    return true;
  return idx >= 0 && unalias (pt)->kind == TK_VOIDPTR;
}

static bool
param_names_value (const Param &p)
{
  return p.is_mut && !(p.type && p.type->kind == TR_PTR);
}

/* The parameter of F that its argument IDX goes to, -1 for the
   receiver.  */

static const Param *
fn_param (FnInfo *f, int idx)
{
  FnDecl *d = f->decl;
  if (!d)
    return nullptr;
  if (idx < 0)
    return d->is_method && !f->is_static_method ? &d->receiver : nullptr;
  const std::vector<Param> &ps = d->sig.params;
  if ((size_t) idx < ps.size ())
    return &ps[idx];
  if (!ps.empty () && ps.back ().is_variadic)
    return &ps.back ();
  return nullptr;
}

/* The names that a statement or a block declares.  */

static void declared_names (Stmt *s, std::set<std::string> &out);

static void
declared_names_block (Block *b, std::set<std::string> &out)
{
  if (b)
    for (Stmt *s : b->stmts)
      declared_names (s, out);
}

static void
declared_names_expr (Expr *e, std::set<std::string> &out)
{
  if (!e || e->kind == E_FN_LIT)
    return;
  if (e->kind == E_LAMBDA)
    for (auto &n : e->names)
      out.insert (n);
  declared_names_expr (e->a, out);
  declared_names_expr (e->b, out);
  declared_names_expr (e->c, out);
  for (Expr *x : e->args)
    declared_names_expr (x, out);
  declared_names_block (e->block, out);
  for (auto &br : e->ifs)
    {
      if (br.is_guard)
	for (auto &n : br.guard_vars)
	  out.insert (n);
      declared_names_expr (br.cond, out);
      declared_names_block (br.body, out);
    }
  for (auto &br : e->matches)
    {
      if (!br.bind_name.empty ())
	out.insert (br.bind_name);
      declared_names_block (br.body, out);
    }
  for (auto &br : e->selects)
    {
      declared_names (br.stmt, out);
      declared_names_block (br.body, out);
    }
}

static void
declared_names (Stmt *s, std::set<std::string> &out)
{
  if (!s)
    return;
  if (s->kind == S_DECL)
    for (Expr *l : s->lhs)
      if (l && l->kind == E_IDENT)
	out.insert (l->name);
  if (!s->key_var.empty ())
    out.insert (s->key_var);
  if (!s->val_var.empty ())
    out.insert (s->val_var);
  for (Expr *x : s->rhs)
    declared_names_expr (x, out);
  declared_names_expr (s->expr, out);
  declared_names (s->init, out);
  declared_names (s->post, out);
  declared_names (s->else_stmt, out);
  declared_names_block (s->body, out);
}

/* The variable that the place E is in: E itself, or what its fields,
   elements or the object it dereferences belong to.  */

static Expr *
place_root (Expr *e)
{
  while (e && (e->kind == E_PAREN || e->kind == E_SELECTOR
	       || e->kind == E_INDEX
	       || (e->kind == E_PREFIX && e->op == T_STAR)))
    e = e->a;
  return e;
}

struct EscapeScan
{
  FnInfo *fn = nullptr;
  Module *mod = nullptr;
  FileUnit *file = nullptr;
  /* The names that are, hold, or refer to what the reference refers to.  */
  std::set<std::string> tainted;
  /* Of those, the names that denote the value that the reference refers
     to, as that of a `mut p T` parameter does, rather than a reference.  */
  std::set<std::string> by_value;
  std::set<std::string> locals;		/* Declared in the body.  */
  std::set<std::string> params;		/* The parameters and receiver.  */
  /* What is followed is the elements of a fixed array that an array
     parameter borrows: copies of the array, and slices of it, refer to
     them too.  */
  bool whole = false;
  /* The variadic parameter, whose elements are the arguments.  */
  std::string variadic;
  bool escapes = false;
  bool changed = false;
};

enum CalleeKind
{
  CALLEE_UNKNOWN,		/* A function value, or not known.  */
  CALLEE_NONE,			/* C functions and intrinsics.  */
  CALLEE_BUILTIN_METHOD,	/* A method of a builtin type.  */
  CALLEE_FNS			/* One of the candidates.  */
};

static bool callee_keeps (EscapeScan &sc, Expr *call, int idx,
			  bool need_by_ref);
static void scan_stmt (EscapeScan &sc, Stmt *s);
static void scan_block (EscapeScan &sc, Block *b);

/* Whether E, the left of a selector call, qualifies a function: `C` or a
   module.  */

static bool
qualifier_p (EscapeScan &sc, Expr *e)
{
  return e && e->kind == E_IDENT && !sc.locals.count (e->name)
	 && !sc.params.count (e->name)
	 && (e->name == "C"
	     || (sc.file && file_scope (sc.file).aliases.count (e->name)));
}

/* The functions that CALL may call, in CANDS.  */

static CalleeKind
resolve_callee (EscapeScan &sc, Expr *call, std::vector<FnInfo *> &cands)
{
  Expr *c = call->a;
  while (c && c->kind == E_PAREN)
    c = c->a;
  if (!c)
    return CALLEE_UNKNOWN;
  if (c->kind == E_TYPE)
    /* A conversion.  */
    return CALLEE_NONE;
  if (c->kind == E_IDENT)
    {
      if (sc.locals.count (c->name) || sc.params.count (c->name))
	return CALLEE_UNKNOWN;
      FnInfo *f = nullptr;
      auto it = sc.mod->fns.find (c->name);
      if (it != sc.mod->fns.end ())
	f = it->second;
      else if (sc.file)
	{
	  FileScope &fs = file_scope (sc.file);
	  import_symbol (fs, c->name);
	  auto si = fs.symbols.find (c->name);
	  if (si != fs.symbols.end ())
	    {
	      auto ft = si->second.first->fns.find (si->second.second);
	      if (ft != si->second.first->fns.end ())
		f = ft->second;
	    }
	}
      if (!f && comp.builtin)
	{
	  auto bi = comp.builtin->fns.find (c->name);
	  if (bi != comp.builtin->fns.end ())
	    f = bi->second;
	}
      if (f)
	{
	  cands.push_back (f);
	  return CALLEE_FNS;
	}
      for (Module *m : comp.module_order)
	if (m->globals.count (c->name) || m->consts.count (c->name))
	  return CALLEE_UNKNOWN;
      /* An intrinsic such as println.  */
      return CALLEE_NONE;
    }
  if (c->kind != E_SELECTOR || !c->a)
    return CALLEE_UNKNOWN;
  if (qualifier_p (sc, c->a))
    {
      if (c->a->name == "C")
	return CALLEE_NONE;
      Module *m = file_scope (sc.file).aliases[c->a->name];
      auto it = m->fns.find (c->name);
      if (it != m->fns.end ())
	{
	  cands.push_back (it->second);
	  return CALLEE_FNS;
	}
      if (m->globals.count (c->name) || m->consts.count (c->name))
	return CALLEE_UNKNOWN;
      /* A conversion to a type of the module.  */
      return CALLEE_NONE;
    }
  if (fn_field_types ().count (c->name))
    return CALLEE_UNKNOWN;
  cands = methods_named (c->name);
  return cands.empty () ? CALLEE_BUILTIN_METHOD : CALLEE_FNS;
}

/* Whether the call that a thread runs, CALL, refers to a place that ROOT_OF
   finds the variable of: a `mut' argument, a receiver or an argument that
   the function takes by reference, which the thread may use after the
   function that starts it returned.  Add the variables to ROOTS if not
   null.  */

static bool
spawn_lends (EscapeScan &sc, Expr *call,
	     const std::function<Expr * (Expr *)> &root_of,
	     std::set<std::string> *roots)
{
  if (!call || call->kind != E_CALL || !call->a)
    return false;
  std::vector<FnInfo *> cands;
  bool known = resolve_callee (sc, call, cands) == CALLEE_FNS, any = false;
  auto by_ref = [&] (int idx) {
    for (FnInfo *f : cands)
      {
	const Param *p = fn_param (f, idx);
	if (p && param_borrows (f, *p, idx))
	  return true;
      }
    return !known;
  };
  auto lend = [&] (Expr *x) {
    /* `&x.f` and `&x[i]` refer to the variable X too.  */
    x = strip_parens (x);
    if (x && x->kind == E_PREFIX && x->op == T_AMP && x->a)
      x = x->a;
    if (Expr *r = root_of (x))
      {
	any = true;
	if (roots)
	  roots->insert (r->name);
      }
  };
  Expr *c = strip_parens (call->a);
  if (c->kind == E_SELECTOR && c->a && !qualifier_p (sc, c->a) && by_ref (-1))
    lend (c->a);
  for (size_t i = 0; i < call->args.size (); i++)
    if (call->args[i]
	&& (call->args[i]->is_mut || (known && by_ref ((int) i))))
      lend (call->args[i]);
  return any;
}


/* The types of the function values that CALL, which resolve_callee does
   not resolve, may call, in OUT: false if they are not known.  */

static bool
fn_value_types (EscapeScan &sc, Expr *call, std::vector<VType *> &out)
{
  Expr *c = call->a;
  while (c && c->kind == E_PAREN)
    c = c->a;
  if (!c)
    return false;
  if (c->kind == E_SELECTOR)
    {
      auto it = fn_field_types ().find (c->name);
      if (it == fn_field_types ().end ())
	return false;
      out = it->second;
      return true;
    }
  if (c->kind != E_IDENT)
    return false;
  if (sc.fn && sc.fn->decl)
    {
      const std::vector<Param> &ps = sc.fn->decl->sig.params;
      for (size_t j = 0; j < ps.size () && j < sc.fn->params.size (); j++)
	if (ps[j].name == c->name)
	  {
	    out.push_back (sc.fn->params[j]);
	    return true;
	  }
    }
  if (sc.locals.count (c->name))
    return false;
  for (Module *m : comp.module_order)
    {
      auto g = m->globals.find (c->name);
      if (g != m->globals.end () && g->second->type)
	{
	  out.push_back (g->second->type);
	  return true;
	}
    }
  return false;
}

/* Whether a value of type T may be, or hold, a reference, for the places
   that a value given to them is stored in by its address.  */

static bool
holds_reference (VType *t, int depth = 0)
{
  if (!t || depth > 6)
    return true;
  VType *u = unalias (t);
  switch (u->kind)
    {
    case TK_PTR: case TK_VOIDPTR:
      return true;
    case TK_ARRAY: case TK_FIXED: case TK_OPTION: case TK_RESULT:
    case TK_CHAN: case TK_SHARED:
      return u->elem && holds_reference (u->elem, depth + 1);
    case TK_MAP:
      return u->elem2 && holds_reference (u->elem2, depth + 1);
    case TK_SUM:
      for (VType *v : sum_variants (u))
	if (v && holds_reference (v, depth + 1))
	  return true;
      return false;
    case TK_IFACE:
      /* Those with mutable fields refer to what they are made from.  */
      resolve_iface (u);
      for (auto &f : u->iface->fields)
	if (f.is_mut)
	  return true;
      return false;
    default:
      return false;
    }
}

/* Whether a field with the name NAME, of any struct, may hold one.  */

static bool
reference_field_p (const std::string &name)
{
  static std::map<std::string, bool> known;
  static size_t indexed_types = (size_t) -1;
  size_t n = 0;
  for (Module *m : comp.module_order)
    n += m->types.size ();
  if (n != indexed_types)
    {
      known.clear ();
      std::vector<VType *> structs;
      for (Module *m : comp.module_order)
	for (auto &kv : m->types)
	  if (kv.second && kv.second->kind == TK_STRUCT && kv.second->st)
	    structs.push_back (kv.second);
      for (VType *t : structs)
	{
	  resolve_struct (t);
	  for (auto &fi : t->st->fields)
	    known[fi.name] |= holds_reference (fi.type);
	}
      indexed_types = n;
    }
  auto it = known.find (name);
  return it == known.end () || it->second;
}

/* The initializer of the local NAME in the block B, if one declaration
   gives it one.  */

static Expr *
local_initializer (Block *b, const std::string &name)
{
  if (b)
    for (Stmt *s : b->stmts)
      {
	if (s->kind == S_DECL && s->lhs.size () == s->rhs.size ())
	  for (size_t i = 0; i < s->lhs.size (); i++)
	    if (s->lhs[i]->kind == E_IDENT && s->lhs[i]->name == name)
	      return s->rhs[i];
	if (Expr *e = local_initializer (s->body, name))
	  return e;
      }
  return nullptr;
}

/* Whether the place E may hold a reference, as far as its names tell.  */

static bool
reference_place_p (EscapeScan &sc, Expr *e)
{
  while (e && (e->kind == E_PAREN || e->kind == E_INDEX))
    e = e->a;
  if (!e)
    return true;
  if (e->kind == E_SELECTOR)
    return reference_field_p (e->name);
  if (e->kind != E_IDENT)
    return true;
  if (sc.fn && sc.fn->decl && sc.params.count (e->name))
    {
      const std::vector<Param> &ps = sc.fn->decl->sig.params;
      for (size_t j = 0; j < ps.size () && j < sc.fn->params.size (); j++)
	if (ps[j].name == e->name)
	  return ps[j].is_variadic || holds_reference (sc.fn->params[j]);
      return holds_reference (sc.fn->recv);
    }
  if (sc.locals.count (e->name))
    {
      Expr *init = sc.fn && sc.fn->decl
		   ? local_initializer (sc.fn->decl->body, e->name) : nullptr;
      /* A variable of a struct, a number or a string takes a copy.  */
      return !init
	     || (init->kind != E_STRUCT_INIT && init->kind != E_INT
		 && init->kind != E_FLOAT && init->kind != E_STRING
		 && init->kind != E_INTERP && init->kind != E_BOOL
		 && !(init->kind == E_IDENT && sc.by_value.count (init->name)));
    }
  for (Module *m : comp.module_order)
    {
      auto g = m->globals.find (e->name);
      if (g != m->globals.end () && g->second->type)
	return holds_reference (g->second->type);
    }
  return true;
}

/* Whether E gives the value that one of the names of SC.by_value denotes,
   as `l` does for `fn (mut l T) f ()`, to what may take its address: that
   of a `mut` parameter is the caller's, so that what keeps it keeps a
   reference to a variable of the caller.  */

static bool
gives_value (EscapeScan &sc, Expr *e)
{
  if (!e || sc.by_value.empty ())
    return false;
  auto tail = [&] (Block *b) {
    return b && !b->stmts.empty () && b->stmts.back ()->kind == S_EXPR
	   && gives_value (sc, b->stmts.back ()->expr);
  };
  switch (e->kind)
    {
    case E_IDENT:
      return sc.by_value.count (e->name) > 0;
    case E_PAREN: case E_AS: case E_LIKELY:
      return gives_value (sc, e->a);
    case E_UNSAFE:
      return gives_value (sc, e->a) || tail (e->block);
    case E_OR:
      return gives_value (sc, e->a) || tail (e->block);
    case E_IF:
      for (auto &br : e->ifs)
	if (tail (br.body))
	  return true;
      return false;
    case E_MATCH:
      for (auto &br : e->matches)
	if (tail (br.body))
	  return true;
      return false;
    case E_ARRAY_LIT: case E_MAP_LIT: case E_STRUCT_INIT: case E_TUPLE:
      for (Expr *x : e->args)
	if (gives_value (sc, x))
	  return true;
      return false;
    case E_CALL:
      /* A conversion, as `?&T(l)` is.  */
      return e->a && e->a->kind == E_TYPE && e->args.size () == 1
	     && gives_value (sc, e->args[0]);
    default:
      return false;
    }
}

/* Whether the conversion CALL takes the address of such a value: to a
   reference, a voidptr or, as V's documentation has it, an integer.  */

static bool
address_conversion_p (EscapeScan &sc, Expr *call)
{
  if (call->args.size () != 1 || !call->a || !gives_value (sc, call->args[0]))
    return false;
  if (call->a->kind == E_TYPE && call->a->type)
    {
      const TypeRef *t = call->a->type;
      while (t && (t->kind == TR_OPTION || t->kind == TR_RESULT))
	t = t->elem;
      return t && t->kind == TR_PTR;
    }
  if (call->a->kind != E_IDENT || sc.locals.count (call->a->name)
      || sc.params.count (call->a->name))
    return false;
  VType *t = primitive_type (call->a->name);
  return t && (t->kind == TK_VOIDPTR || t->kind == TK_PTR
	       || (t->kind == TK_INT && t->bits >= 32));
}

/* Whether E may be, or hold, the reference that SC follows.  */

static bool
derives (EscapeScan &sc, Expr *e)
{
  if (!e)
    return false;
  switch (e->kind)
    {
    case E_IDENT:
      return sc.tainted.count (e->name) && !sc.by_value.count (e->name);
    case E_PAREN:
      return derives (sc, e->a);
    case E_PREFIX:
      if (e->op == T_AMP)
	{
	  Expr *r = place_root (e->a);
	  return (r && r->kind == E_IDENT && sc.tainted.count (r->name))
		 || derives (sc, e->a);
	}
      /* A value read through the reference is not the reference, but
	 for a borrowed array, which refers to the same elements.  */
      return sc.whole && e->op == T_STAR && derives (sc, e->a);
    case E_INDEX:
      /* An element of the variadic parameter is an argument.  */
      if (!sc.variadic.empty () && e->a && e->a->kind == E_IDENT
	  && e->a->name == sc.variadic)
	return true;
      if (sc.whole && is_slice_expr (e))
	{
	  Expr *r = place_root (e->a);
	  return (r && r->kind == E_IDENT && sc.tainted.count (r->name))
		 || derives (sc, e->a);
	}
      return false;
    case E_SELECTOR:
      /* A value read from what the reference refers to, or a pointer
	 stored there, is not the reference.  */
      return false;
    case E_FN_LIT:
      /* A closure that captures a `mut` parameter keeps its reference.  */
      if (e->fn)
	for (auto &c : e->fn->captures)
	  if (sc.tainted.count (c.name))
	    return true;
      return false;
    case E_STRUCT_INIT:
      for (size_t i = 0; i < e->args.size (); i++)
	if (gives_value (sc, e->args[i])
	    && (i >= e->names.size () || e->names[i].empty ()
		|| reference_field_p (e->names[i])))
	  return true;
      break;
    case E_ARRAY_INIT:
      if (e->type && e->type->elem && e->type->elem->kind == TR_PTR)
	for (Expr *x : e->args)
	  if (gives_value (sc, x))
	    return true;
      break;
    case E_CALL:
      if (address_conversion_p (sc, e))
	return true;
      break;
    default:
      break;
    }
  /* Calls, casts, conditionals, literals...: any part that may be.  */
  if (derives (sc, e->a) || derives (sc, e->b) || derives (sc, e->c))
    return true;
  for (Expr *x : e->args)
    if (derives (sc, x))
      return true;
  auto tail = [&] (Block *b) {
    return b && !b->stmts.empty () && b->stmts.back ()->kind == S_EXPR
	   && derives (sc, b->stmts.back ()->expr);
  };
  for (auto &br : e->ifs)
    if (tail (br.body))
      return true;
  for (auto &br : e->matches)
    if (tail (br.body))
      return true;
  return tail (e->block);
}

/* The reference that SC follows flows into the place LHS.  */

static void
flows_into (EscapeScan &sc, Expr *lhs)
{
  Expr *r = place_root (lhs);
  if (r && r == lhs && r->kind == E_IDENT && sc.locals.count (r->name))
    {
      if (sc.tainted.insert (r->name).second)
	sc.changed = true;
      return;
    }
  sc.escapes = true;
}

static void
scan_expr (EscapeScan &sc, Expr *e)
{
  if (!e || sc.escapes)
    return;
  switch (e->kind)
    {
    case E_CALL:
      {
	Expr *c = e->a;
	while (c && c->kind == E_PAREN)
	  c = c->a;
	if (c && c->kind == E_SELECTOR && c->a && !qualifier_p (sc, c->a))
	  {
	    Expr *r = place_root (c->a);
	    if (((r && r->kind == E_IDENT && sc.tainted.count (r->name))
		 || derives (sc, c->a))
		&& callee_keeps (sc, e, -1, true))
	      sc.escapes = true;
	  }
	for (size_t i = 0; i < e->args.size () && !sc.escapes; i++)
	  {
	    Expr *a = e->args[i];
	    Expr *r = place_root (a);
	    bool place = r && r->kind == E_IDENT && sc.tainted.count (r->name);
	    bool value = derives (sc, a)
			 /* `[l]` for an array of references.  */
			 || (!place && gives_value (sc, a));
	    if ((place || value) && callee_keeps (sc, e, (int) i, !value))
	      sc.escapes = true;
	  }
	break;
      }
    case E_SPAWN:
      if (derives (sc, e->a)
	  || spawn_lends (sc, e->a, [&] (Expr *x) {
	       Expr *r = place_root (x);
	       return r && r->kind == E_IDENT && sc.tainted.count (r->name)
		      ? r : nullptr;
	     }, nullptr))
	sc.escapes = true;
      break;
    case E_FN_LIT:
      if (derives (sc, e))
	sc.escapes = true;
      return;
    case E_INFIX:
      if (e->op == T_SHL || e->op == T_ARROW)
	{
	  if (derives (sc, e->b)
	      || (gives_value (sc, e->b) && reference_place_p (sc, e->a)))
	    {
	      /* Another thread may take it out of a channel.  */
	      if (e->op == T_ARROW)
		sc.escapes = true;
	      else
		flows_into (sc, e->a);
	    }
	}
      break;
    default:
      break;
    }
  scan_expr (sc, e->a);
  scan_expr (sc, e->b);
  scan_expr (sc, e->c);
  for (Expr *x : e->args)
    scan_expr (sc, x);
  scan_block (sc, e->block);
  for (auto &br : e->ifs)
    {
      scan_expr (sc, br.cond);
      if (br.is_guard && derives (sc, br.cond))
	for (auto &n : br.guard_vars)
	  if (sc.tainted.insert (n).second)
	    sc.changed = true;
      scan_block (sc, br.body);
    }
  for (auto &br : e->matches)
    scan_block (sc, br.body);
  for (auto &br : e->selects)
    {
      scan_stmt (sc, br.stmt);
      scan_block (sc, br.body);
    }
}

/* Whether the value IDX of those that the function of SC returns may be, or
   hold, a reference.  */

static bool
returns_reference (EscapeScan &sc, size_t idx)
{
  VType *t = sc.fn ? sc.fn->ret : nullptr;
  if (!t)
    return true;
  VType *u = unalias (t);
  if ((u->kind == TK_OPTION || u->kind == TK_RESULT) && u->elem)
    u = unalias (u->elem);
  if (u->kind == TK_TUPLE)
    return idx >= u->elems.size () || holds_reference (u->elems[idx]);
  return holds_reference (u);
}

static void
scan_stmt (EscapeScan &sc, Stmt *s)
{
  if (!s || sc.escapes)
    return;
  switch (s->kind)
    {
    case S_RETURN:
      for (size_t i = 0; i < s->rhs.size (); i++)
	if (derives (sc, s->rhs[i])
	    || (gives_value (sc, s->rhs[i]) && returns_reference (sc, i)))
	  sc.escapes = true;
      break;
    case S_DECL:
    case S_ASSIGN:
      for (size_t i = 0; i < s->lhs.size (); i++)
	{
	  Expr *r = s->rhs.size () == s->lhs.size () ? s->rhs[i]
		    : s->rhs.empty () ? nullptr : s->rhs[0];
	  if (derives (sc, r)
	      /* A declared variable gets a copy of the value.  */
	      || (s->kind == S_ASSIGN && gives_value (sc, r)
		  && reference_place_p (sc, s->lhs[i])))
	    flows_into (sc, s->lhs[i]);
	}
      break;
    case S_FOR_IN:
      /* The elements of what holds the reference may be it.  */
      if (derives (sc, s->expr))
	for (const std::string *n : { &s->key_var, &s->val_var })
	  if (!n->empty () && sc.tainted.insert (*n).second)
	    sc.changed = true;
      break;
    default:
      break;
    }
  for (Expr *x : s->lhs)
    scan_expr (sc, x);
  for (Expr *x : s->rhs)
    scan_expr (sc, x);
  scan_expr (sc, s->expr);
  scan_stmt (sc, s->init);
  scan_stmt (sc, s->post);
  scan_stmt (sc, s->else_stmt);
  scan_block (sc, s->body);
}

static void
scan_block (EscapeScan &sc, Block *b)
{
  if (b)
    for (Stmt *s : b->stmts)
      scan_stmt (sc, s);
}

/* Whether the function F may keep, beyond a call, the reference that its
   parameter IDX, -1 for the receiver, is or holds.  */

static bool
fn_keeps_param (FnInfo *f, int idx, bool whole = false)
{
  if (f->generic_of)
    f = f->generic_of;
  FnDecl *d = f->decl;
  if (!d || f->is_c)
    return false;
  if (!d->body)
    /* An interface method, implemented elsewhere.  */
    return true;
  const Param *p = fn_param (f, idx);
  if (!p || p->name.empty () || p->name == "_")
    return false;
  static std::map<std::pair<FnDecl *, int>, bool> memo;
  auto key = std::make_pair (d, whole ? -2 - idx : idx);
  auto it = memo.find (key);
  if (it != memo.end ())
    /* Recursion assumes the worst until the answer is known.  */
    return it->second;
  memo[key] = true;
  EscapeScan sc;
  sc.fn = f;
  sc.mod = f->mod;
  sc.file = d->file;
  sc.tainted.insert (p->name);
  sc.whole = whole;
  if (p->is_variadic)
    sc.variadic = p->name;
  if (param_names_value (*p) && !whole)
    {
      /* But for an interface, whose copies refer to what it holds, the
	 argument that a `mut` interface parameter refers to, for what an
	 interface may refer to, and for a `mut a ?T`, which becomes a
	 `?&T` that refers to the argument.  */
      VType *pt = idx < 0 ? f->recv
		  : (size_t) idx < f->params.size () ? f->params[idx]
		  : nullptr;
      if (!pt || (unalias (pt)->kind != TK_IFACE && !may_back_iface (pt)
		  && !(p->is_mut && mut_opt_param_p (pt))))
	sc.by_value.insert (p->name);
    }
  declared_names_block (d->body, sc.locals);
  for (auto &q : d->sig.params)
    sc.params.insert (q.name);
  if (d->is_method)
    sc.params.insert (d->receiver.name);
  for (int pass = 0; pass < 8; pass++)
    {
      sc.changed = false;
      scan_block (sc, d->body);
      if (sc.escapes || !sc.changed)
	break;
    }
  if (sc.changed && !sc.escapes)
    /* Did not settle.  */
    sc.escapes = true;
  memo[key] = sc.escapes;
  return sc.escapes;
}

/* Whether the function F may keep the reference that its parameter IDX
   is, for the argument lowering: a function value may.  */

bool
v_fn_may_keep_param (FnInfo *f, int idx)
{
  if (!f)
    return true;
  if (f->is_c)
    return false;
  if (!(f->generic_of ? f->generic_of : f)->decl)
    return true;
  return fn_keeps_param (f, idx);
}

/* Whether the parameter IDX of F is an array that a fixed array passed to
   it lends its elements to: `mut a []T`, `a &[]T` or `a ?&[]T`.  */

static bool
array_borrowing_param (FnInfo *f, int idx)
{
  VType *pt = nullptr;
  if (idx >= 0 && (size_t) idx < f->params.size ())
    pt = f->params[idx];
  else if (idx >= 0 && f->variadic && !f->params.empty ()
	   && f->params.back ())
    pt = f->params.back ()->elem;
  if (!pt)
    return false;
  VType *u = unalias (pt);
  if (u->kind == TK_OPTION && u->elem)
    u = unalias (u->elem);
  if (u->kind == TK_PTR && u->elem)
    u = unalias (u->elem);
  return u->kind == TK_ARRAY;
}

/* Whether the callee of CALL may keep the reference that its argument
   IDX, -1 for the receiver of a method, is or holds.  With NEED_BY_REF,
   the argument is a place that only a parameter passed by reference
   borrows; a parameter passed by value gets a copy of it.  */

static bool
callee_keeps (EscapeScan &sc, Expr *call, int idx, bool need_by_ref)
{
  std::vector<FnInfo *> cands;
  switch (resolve_callee (sc, call, cands))
    {
    case CALLEE_UNKNOWN:
      {
	/* A function value may keep what it is passed, unless it takes
	   a place that it would borrow by value.  */
	std::vector<VType *> fts;
	if (!need_by_ref || idx < 0 || !fn_value_types (sc, call, fts))
	  return true;
	for (VType *ft : fts)
	  if (fn_type_by_ref (ft, idx))
	    return true;
	return false;
      }
    case CALLEE_NONE:
      return false;
    case CALLEE_BUILTIN_METHOD:
      /* The methods of arrays, maps and strings keep no reference to
	 their receiver or to what their arguments are in, but they may
	 store the references that their arguments are (insert,
	 prepend).  */
      return idx >= 0 && !need_by_ref;
    case CALLEE_FNS:
      break;
    }
  for (FnInfo *f : cands)
    {
      const Param *p = fn_param (f, idx);
      if (!p)
	continue;
      if ((need_by_ref || idx < 0) && !param_borrows (f, *p, idx))
	continue;
      if (fn_keeps_param (f, idx))
	return true;
    }
  return false;
}

/* A call that passes a local, or a part of it, by reference to a callee
   that may keep the reference.  */

struct BorrowSite
{
  /* The functions that may keep it: none for a function value.  */
  std::vector<FnInfo *> cands;
  /* The functions that may keep the elements of a fixed array passed to
     an array parameter, by keeping a copy of the array.  */
  std::vector<FnInfo *> whole_cands;
  int idx = 0;			/* The argument, -1 for the receiver.  */
  std::string path;		/* Which part of the local (strip_place).  */
  bool direct = false;		/* The local itself, not a part of it.  */
  bool elem = false;		/* An element of it.  */
};

typedef std::map<std::string, std::vector<BorrowSite> > BorrowMap;

/* Add to HEAP the locals of the function F whose own storage it passes by
   reference, without `&`, to a callee that may keep the reference, and
   to BORROWS the calls that pass a local so if it is not a reference
   itself, which passes its value, and if its type fits the callee.  */

static void
collect_borrowed_heap (FnInfo *f, std::set<std::string> &heap,
		       BorrowMap &borrows)
{
  FnDecl *d = f->decl;
  if (!d || !d->body)
    return;
  EscapeScan sc;
  sc.fn = f;
  sc.mod = f->mod;
  sc.file = d->file;
  declared_names_block (d->body, sc.locals);
  for (auto &p : d->sig.params)
    {
      sc.params.insert (p.name);
      if (!param_by_ref (p))
	sc.locals.insert (p.name);
    }
  if (d->is_method)
    {
      sc.params.insert (d->receiver.name);
      if (!param_by_ref (d->receiver))
	sc.locals.insert (d->receiver.name);
    }
  /* The local that the place E is in.  */
  auto local_root = [&] (Expr *e, BorrowSite &b) -> Expr * {
    while (e && e->kind == E_PAREN)
      e = e->a;
    b.direct = e && e->kind == E_IDENT;
    b.path.clear ();
    strip_place (e, b.path);
    while (e && (e->kind == E_PAREN || e->kind == E_SELECTOR
		 || e->kind == E_INDEX))
      {
	if (e->kind == E_INDEX)
	  b.elem = true;
	e = e->a;
      }
    return e && e->kind == E_IDENT && sc.locals.count (e->name) ? e
	   : nullptr;
  };
  std::function<void (Expr *)> walk;
  std::function<void (Block *)> walk_block;
  std::function<void (Stmt *)> walk_stmt = [&] (Stmt *s) {
    if (!s)
      return;
    for (Expr *x : s->lhs)
      walk (x);
    for (Expr *x : s->rhs)
      walk (x);
    walk (s->expr);
    walk_stmt (s->init);
    walk_stmt (s->post);
    walk_stmt (s->else_stmt);
    walk_block (s->body);
  };
  walk_block = [&] (Block *b) {
    if (b)
      for (Stmt *s : b->stmts)
	walk_stmt (s);
  };
  walk = [&] (Expr *e) {
    if (!e || e->kind == E_FN_LIT)
      return;
    if (e->kind == E_SPAWN)
      spawn_lends (sc, e->a, [&] (Expr *x) {
	BorrowSite b;
	return local_root (x, b);
      }, &heap);
    if (e->kind == E_CALL && e->a)
      {
	std::vector<FnInfo *> cands;
	CalleeKind kind = resolve_callee (sc, e, cands);
	std::vector<VType *> fts;
	bool fts_known = kind == CALLEE_UNKNOWN
			 && fn_value_types (sc, e, fts);
	Expr *c = e->a;
	while (c && c->kind == E_PAREN)
	  c = c->a;
	if (kind == CALLEE_FNS && c->kind == E_SELECTOR && c->a
	    && !qualifier_p (sc, c->a))
	  {
	    BorrowSite b;
	    b.idx = -1;
	    if (Expr *r = local_root (c->a, b))
	      {
		for (FnInfo *m : cands)
		  {
		    const Param *p = fn_param (m, -1);
		    if (p && param_by_ref (*p) && fn_keeps_param (m, -1))
		      b.cands.push_back (m);
		  }
		if (!b.cands.empty ())
		  borrows[r->name].push_back (b);
	      }
	  }
	/* What an interface declares, which may be what is called.  */
	const std::vector<VType *> *declared = nullptr;
	if (kind != CALLEE_UNKNOWN && kind != CALLEE_NONE
	    && c->kind == E_SELECTOR && c->a && !qualifier_p (sc, c->a))
	  {
	    auto it = iface_method_types ().find (plain_name (c->name));
	    if (it != iface_method_types ().end ())
	      declared = &it->second;
	  }
	auto declared_by_ref = [&] (size_t i, bool slot) {
	  if (declared)
	    for (VType *ft : *declared)
	      if (fn_type_by_ref (ft, i, slot))
		return true;
	  return false;
	};
	for (size_t i = 0; i < e->args.size (); i++)
	  {
	    Expr *a = e->args[i];
	    BorrowSite b;
	    b.idx = (int) i;
	    /* `&x.f` and `&x[i]`, a part of a local, which `&x` already
	       keeps on the heap: on the heap too if the callee may keep the
	       reference.  */
	    Expr *ax = a;
	    while (ax && ax->kind == E_PAREN)
	      ax = ax->a;
	    if (ax && ax->kind == E_PREFIX && ax->op == T_AMP && ax->a)
	      {
		Expr *r = local_root (ax->a, b);
		if (!r || b.direct)
		  continue;
		if (kind == CALLEE_UNKNOWN || declared_by_ref (i, false))
		  borrows[r->name].push_back (b);
		else if (kind == CALLEE_FNS)
		  {
		    for (FnInfo *cf : cands)
		      if (fn_param (cf, (int) i) && fn_keeps_param (cf, (int) i))
			b.cands.push_back (cf);
		    if (!b.cands.empty ())
		      borrows[r->name].push_back (b);
		  }
		continue;
	      }
	    Expr *r = local_root (a, b);
	    if (!r)
	      continue;
	    if (kind == CALLEE_UNKNOWN)
	      {
		/* A function value.  */
		bool by_ref = !fts_known, slot = !fts_known;
		for (VType *ft : fts)
		  {
		    by_ref |= fn_type_by_ref (ft, i);
		    slot |= fn_type_by_ref (ft, i, true);
		  }
		if (!by_ref)
		  continue;
		borrows[r->name].push_back (b);
		if (slot && a->is_mut && b.direct)
		  heap.insert (r->name);
		continue;
	      }
	    if (declared_by_ref (i, false))
	      {
		borrows[r->name].push_back (b);
		if (a->is_mut && b.direct && declared_by_ref (i, true))
		  heap.insert (r->name);
		continue;
	      }
	    if (kind != CALLEE_FNS)
	      continue;
	    for (FnInfo *cf : cands)
	      {
		const Param *p = fn_param (cf, (int) i);
		if (!p || !param_borrows (cf, *p, (int) i))
		  continue;
		if (!fn_keeps_param (cf, (int) i))
		  {
		    if (array_borrowing_param (cf, (int) i)
			&& fn_keeps_param (cf, (int) i, true))
		      b.whole_cands.push_back (cf);
		    continue;
		  }
		if (!param_names_value (*p) && p->is_mut && b.direct)
		  /* `mut p &T` takes the local's own storage.  */
		  heap.insert (r->name);
		else
		  b.cands.push_back (cf);
	      }
	    if (!b.cands.empty () || !b.whole_cands.empty ())
	      borrows[r->name].push_back (b);
	  }
      }
    walk (e->a);
    walk (e->b);
    walk (e->c);
    for (Expr *x : e->args)
      walk (x);
    walk_block (e->block);
    for (auto &br : e->ifs)
      {
	walk (br.cond);
	walk_block (br.body);
      }
    for (auto &br : e->matches)
      walk_block (br.body);
    for (auto &br : e->selects)
      {
	walk_stmt (br.stmt);
	walk_block (br.body);
      }
  };
  walk_block (d->body);
}

/* Whether the type T has a type parameter in it.  */

static bool
has_type_param (VType *t, int depth = 0)
{
  if (!t || depth > 4)
    return false;
  if (t->kind == TK_GENERIC || t->is_generic_template)
    return true;
  if (has_type_param (t->elem, depth + 1)
      || has_type_param (t->elem2, depth + 1))
    return true;
  for (VType *x : t->elems)
    if (has_type_param (x, depth + 1))
      return true;
  return false;
}

/* Whether a reference to a P, a receiver or a parameter passed by
   reference, may refer to a local of type T, or to what is embedded in
   it.  */

static bool
type_fits (VType *p, VType *t, int depth = 0)
{
  if (!p || !t || depth > 8)
    return true;
  VType *pu = unalias (p), *tu = unalias (t);
  if (pu->kind == TK_OPTION && pu->elem)
    {
      p = pu->elem;
      pu = unalias (p);
    }
  if (pu->kind == TK_PTR && tu->kind != TK_PTR && pu->elem)
    {
      p = pu->elem;
      pu = unalias (p);
    }
  /* A fixed array passed to an array of its elements, which borrows
     them.  */
  if (pu->kind == TK_ARRAY && tu->kind == TK_FIXED && pu->elem && tu->elem
      && unalias (pu->elem) == unalias (tu->elem))
    return true;
  if (has_type_param (pu) || pu->kind == TK_IFACE || pu->kind == TK_SUM
      || pu->kind == TK_ERROR || pu->kind == TK_VOIDPTR)
    return true;
  if (p == t || pu == tu
      || (!pu->cname.empty () && pu->cname == tu->cname))
    return true;
  if (tu->generic_of
      && (tu->generic_of == pu || tu->generic_of == pu->generic_of))
    return true;
  if (tu->kind == TK_STRUCT && tu->st)
    for (auto &fi : tu->st->fields)
      if (fi.is_embed && type_fits (p, fi.type, depth + 1))
	return true;
  return false;
}

/* Whether the call B keeps a reference to a local of type T.  */

static bool
borrow_applies (const BorrowSite &b, VType *t)
{
  VType *u = unalias (t);
  /* Not one to what the local refers to.  */
  if (!b.direct && !part_in_storage (t, b.path))
    return false;
  if (!b.whole_cands.empty ())
    {
      /* The elements of a fixed array, or of one in the local, that an
	 array parameter borrows.  */
      if (!b.direct && (u->kind == TK_FIXED || u->kind == TK_STRUCT))
	return true;
      if (b.direct && u->kind == TK_FIXED)
	for (FnInfo *f : b.whole_cands)
	  if (array_borrowing_param (f, b.idx))
	    return true;
      if (b.cands.empty ())
	return false;
    }
  if (b.elem)
    /* The elements of other containers are not in the local.  */
    return u->kind == TK_FIXED || u->kind == TK_STRUCT;
  if (!b.direct)
    /* A field: in the local only for these.  */
    return u->kind == TK_STRUCT || u->kind == TK_FIXED || u->kind == TK_SUM
	   || u->kind == TK_OPTION || u->kind == TK_RESULT
	   || u->kind == TK_GENERIC;
  /* A reference passes its value.  */
  if (u->kind == TK_PTR || u->kind == TK_VOIDPTR || u->kind == TK_FN)
    return false;
  if (b.cands.empty ())
    return true;
  for (FnInfo *f : b.cands)
    {
      VType *p;
      if (b.idx < 0)
	p = f->recv;
      else if ((size_t) b.idx < f->params.size ())
	p = f->params[b.idx];
      else if (f->variadic && !f->params.empty ())
	p = f->params.back () ? f->params.back ()->elem : nullptr;
      else
	p = nullptr;
      if (type_fits (p, t))
	return true;
    }
  return false;
}

/* The locals of the function being lowered that live on the heap because
   their address escapes, and the calls that may keep a reference to
   locals.  */
static std::set<std::string> *heap_locals;
static BorrowMap *borrowed_locals;

/* Those of a function literal, while its body is lowered, and those of
   what was lowered before it, which they replace.  */

struct HeapLocalsState
{
  std::set<std::string> heap;
  BorrowMap borrowed;
  std::set<std::string> *saved_heap = nullptr;
  BorrowMap *saved_borrowed = nullptr;
};

/* The locals of the function literal FD, of parameters of types PTYPES,
   in MOD, that live on the heap, as those of a function do, for the
   lowering of its body, up to end_closure_heap_locals.  */

HeapLocalsState *
begin_closure_heap_locals (FnDecl *fd, Module *mod,
			   const std::vector<VType *> &ptypes)
{
  HeapLocalsState *s = new HeapLocalsState ();
  if (fd && fd->body)
    {
      collect_addr_taken_block (fd->body, s->heap);
      collect_escaping_part_aliases (fd->body, s->heap);
      FnInfo f;
      f.decl = fd;
      f.mod = mod;
      f.params = ptypes;
      collect_bound_mut_refs (&f, s->heap);
      collect_borrowed_heap (&f, s->heap, s->borrowed);
    }
  s->saved_heap = heap_locals;
  s->saved_borrowed = borrowed_locals;
  heap_locals = &s->heap;
  borrowed_locals = &s->borrowed;
  return s;
}

void
end_closure_heap_locals (HeapLocalsState *s)
{
  heap_locals = s->saved_heap;
  borrowed_locals = s->saved_borrowed;
  delete s;
}

/* The expression whose value that of the initializer E is, that of the
   last statement of an unsafe block.  */

static Expr *
init_tail (Expr *e)
{
  while (e && (e->kind == E_PAREN
	       || (e->kind == E_UNSAFE && e->block && !e->block->stmts.empty ()
		   && e->block->stmts.back ()->kind == S_EXPR)))
    e = e->kind == E_PAREN ? e->a : e->block->stmts.back ()->expr;
  return e;
}

/* The locals of blocks in the initializer VALUE of a constant or a global
   of MOD, in FILE, that live on the heap, as those of a function that
   returns VALUE do, while the initializer is lowered.  */

struct InitHeapLocals
{
  InitHeapLocals (Expr *value, Module *mod, FileUnit *file)
  {
    if (!value)
      return;
    ret.kind = S_RETURN;
    ret.loc = value->loc;
    ret.rhs.push_back (value);
    body.stmts.push_back (&ret);
    fd.body = &body;
    fd.mod = mod;
    fd.file = file;
    state = begin_closure_heap_locals (&fd, mod, std::vector<VType *> ());
  }
  ~InitHeapLocals ()
  {
    if (state)
      end_closure_heap_locals (state);
    fd.body = nullptr;
  }
  Stmt ret;
  Block body;
  FnDecl fd;
  HeapLocalsState *state = nullptr;
};

static bool
is_heap_local (const std::string &name, VType *t)
{
  if (heap_locals && heap_locals->count (name))
    return true;
  /* Of the parts whose addresses escape, as V's documentation has it, those
     that are in the variable.  */
  if (heap_locals)
    {
      std::string p = part_entry (name, "");
      for (auto it = heap_locals->lower_bound (p + "\x02");
	   it != heap_locals->end () && it->compare (0, p.size (), p) == 0;
	   ++it)
	if ((*it)[p.size ()] == '\x02'
	    && part_in_storage (t, it->substr (p.size ())))
	  return true;
    }
  if (t && heap_locals && heap_locals->count ("\x01in " + name)
      && (unalias (t)->kind == TK_FIXED || unalias (t)->kind == TK_STRUCT))
    return true;
  /* The official compiler has closures share the fixed arrays that they
     capture with `mut`.  */
  if (flag_v_issue_compatible && t && unalias (t)->kind == TK_FIXED
      && heap_locals && heap_locals->count ("\x01mut " + name))
    return true;
  if (!t || !borrowed_locals)
    return false;
  auto it = borrowed_locals->find (name);
  if (it == borrowed_locals->end ())
    return false;
  for (const BorrowSite &b : it->second)
    if (borrow_applies (b, t))
      return true;
  return false;
}

/* The variable that the new variable initialized with E refers to what it
   refers to, as with the official compiler, where V's documentation has a
   copy: a capture of a `mut` parameter or receiver of a @[heap] struct.  */

static Expr *
captured_heap_ref (FnCtx &fc, Expr *e)
{
  Expr *x = init_tail (e);
  if (!flag_v_issue_compatible || !x || x->kind != E_IDENT)
    return nullptr;
  LocalVar *lv = fc.lookup_var (x->name);
  if (!lv || !lv->captured_ref || !lv->type)
    return nullptr;
  VType *u = unalias (lv->type);
  return u->kind == TK_STRUCT && u->st && u->st->is_heap ? x : nullptr;
}

/* Declare a local variable NAME of type T, initialized with INIT (which
   may be null for zero).  Returns the LocalVar.  */

static LocalVar *
declare_local (FnCtx &fc, const std::string &name, VType *t, tree init,
	       bool is_mut, location_t loc)
{
  tree gt = gcc_type (t);
  /* A @[heap] struct lives on the heap, as V's documentation has it.  */
  VType *ut = unalias (t);
  bool heap_struct = ut && ut->kind == TK_STRUCT && ut->st && ut->st->is_heap;
  if (name != "_" && t->kind != TK_VOID
      && (is_heap_local (name, t) || (is_mut && may_back_iface (t))
	  || heap_struct))
    {
      /* The address of this local escapes: keep it on the heap.  */
      tree pt = build_pointer_type (gt);
      tree p = fc.make_var (pt, name.c_str ());
      DECL_SOURCE_LOCATION (p) = loc;
      tree alloc = fold_convert (pt, build_alloc (TYPE_SIZE_UNIT (gt),
						  !type_contains_pointers (t),
						  gt));
      fc.add (build2 (MODIFY_EXPR, pt, p, alloc));
      if (init)
	fc.add (build2 (MODIFY_EXPR, gt, build_simple_mem_ref (p), init));
      LocalVar *lv = fc.declare (name, t, p, is_mut, loc);
      lv->is_ref = true;
      return lv;
    }
  tree v = fc.make_var (gt, name == "_" ? nullptr : name.c_str ());
  DECL_SOURCE_LOCATION (v) = loc;
  if (init)
    fc.add (build2 (MODIFY_EXPR, gt, v, init));
  else
    {
      Value z = zero_val (t);
      fc.add (build2 (MODIFY_EXPR, gt, v, z.t));
    }
  if (name == "_")
    return nullptr;
  return fc.declare (name, t, v, is_mut, loc);
}

/* declare_local, for the other parts of the front end.  */

LocalVar *
v_declare_local (FnCtx &fc, const std::string &name, VType *t, tree init,
		 bool is_mut, location_t loc)
{
  return declare_local (fc, name, t, init, is_mut, loc);
}

void
v_declare_err (FnCtx &fc, tree err, location_t loc)
{
  LocalVar *lv = is_heap_local ("err", bt.ierror)
		 ? declare_local (fc, "err", bt.ierror, err, false, loc)
		 : fc.declare ("err", bt.ierror, err, false, loc);
  lv->implicit = true;
}

static void begin_before_vinit (FnCtx &fc, FnInfo *f);

/* Emit the body of the V function F.  */

void
emit_fn_body (FnInfo *f)
{
  if (f->body_emitted || !f->emit_body || !f->decl || !f->decl->body)
    return;
  f->body_emitted = true;
  tree fndecl = get_fn_decl (f);
  FnCtx fc;
  fc.fn = f;
  fc.body = f->decl->body;
  fc.mod = f->mod;
  fc.file = f->decl->file;
  fc.subst = f->subst;
  fc.fndecl = fndecl;
  fc.ret = f->ret;
  if (find_attr (f->decl->attrs, "unsafe"))
    fc.unsafe_fn = true;
  if (fc.file && fc.file->is_translated)
    {
      fc.unsafe_depth++;
      fc.unsafe_auto++;
    }
  std::set<std::string> heap;
  BorrowMap borrowed;
  collect_addr_taken_block (f->decl->body, heap);
  collect_escaping_part_aliases (f->decl->body, heap);
  collect_bound_mut_refs (f, heap);
  collect_borrowed_heap (f, heap, borrowed);
  std::set<std::string> *saved_heap = heap_locals;
  BorrowMap *saved_borrowed = borrowed_locals;
  heap_locals = &heap;
  borrowed_locals = &borrowed;

  current_function_decl = fndecl;
  allocate_struct_function (fndecl, false);
  input_location = f->decl->loc;

  fc.push_scope ();
  fc.push_stmts ();

  /* Parameters.  */
  tree parms = NULL_TREE;
  tree *pp = &parms;
  tree argt = TYPE_ARG_TYPES (TREE_TYPE (fndecl));
  auto add_parm = [&] (const std::string &name, location_t loc) -> tree {
    tree type = TREE_VALUE (argt);
    argt = TREE_CHAIN (argt);
    tree p = build_decl (loc, PARM_DECL,
			 name.empty () || name == "_" ? NULL_TREE
			 : get_identifier (name.c_str ()), type);
    DECL_ARG_TYPE (p) = type;
    DECL_CONTEXT (p) = fndecl;
    TREE_USED (p) = 1;
    *pp = p;
    pp = &DECL_CHAIN (p);
    return p;
  };
  if (f->recv && !f->is_static_method)
    {
      Param &r = f->decl->receiver;
      check_import_name (fc, f->decl->file, r.name, r.loc);
      check_shadowing (fc, r.name, r.loc, ShadowKind::receiver);
      tree p = add_parm (r.name, r.loc);
      VType *rt_ = f->recv;
      bool explicit_ptr = r.type && r.type->kind == TR_PTR;
      if (f->recv_shared)
	{
	  LocalVar *lv = fc.declare (r.name, rt_, p, true, r.loc);
	  lv->is_shared = true;
	}
      else if (explicit_ptr)
	fc.declare (r.name, ptr_to (rt_), p, r.is_mut, r.loc);
      else if (f->recv_ptr)
	{
	  LocalVar *lv = fc.declare (r.name, rt_, p, true, r.loc);
	  lv->is_ref = true;
	  lv->is_mut_param = r.is_mut;
	}
      else if (is_heap_local (r.name, rt_))
	/* Copy the receiver to the heap if its address escapes.  */
	declare_local (fc, r.name, rt_, p, false, r.loc);
      else
	fc.declare (r.name, rt_, p, false, r.loc);
    }
  for (size_t i = 0; i < f->params.size (); i++)
    {
      Param &pd = f->decl->sig.params[i];
      tree p = add_parm (pd.name, pd.loc);
      if (pd.name.empty () || pd.name == "_")
	continue;
      check_import_name (fc, f->decl->file, pd.name, pd.loc);
      check_shadowing (fc, pd.name, pd.loc, ShadowKind::param,
		       f->params[i]);
      if (pd.is_shared)
	{
	  LocalVar *lv = fc.declare (pd.name, f->params[i], p, true, pd.loc);
	  lv->is_shared = true;
	}
      else if (f->param_mut[i])
	{
	  LocalVar *lv = fc.declare (pd.name, f->params[i], p, true, pd.loc);
	  lv->is_ref = true;
	  lv->is_mut_param = true;
	  lv->opt_ref = mut_opt_param_p (f->params[i]);
	  lv->is_generic_mut
	    = pd.type && pd.type->kind == TR_NAME && pd.type->mod.empty ()
	      && std::find (f->decl->generic_params.begin (),
			    f->decl->generic_params.end (), pd.type->name)
		 != f->decl->generic_params.end ();
	}
      else if (is_heap_local (pd.name, f->params[i]))
	{
	  /* Copy the parameter to the heap if its address escapes.  */
	  declare_local (fc, pd.name, f->params[i], p, false, pd.loc);
	}
      else
	fc.declare (pd.name, f->params[i], p, false, pd.loc);
    }
  /* A parameter of a generic type that a reference instantiates
     compares what it refers to, as with the official compiler, rather
     than by address as one written as a reference does.  */
  std::set<std::string> generic_typed;
  if (f->decl)
    for (const Param &pd : f->decl->sig.params)
      if (pd.type && pd.type->kind == TR_NAME && pd.type->mod.empty ()
	  && std::find (f->decl->generic_params.begin (),
			f->decl->generic_params.end (), pd.type->name)
	     != f->decl->generic_params.end ())
	generic_typed.insert (pd.name);
  if (!fc.scopes.empty ())
    for (auto &v : fc.scopes.back ().vars)
      {
	v.second->is_param = true;
	v.second->ref_param = !v.second->is_mut && !v.second->is_mut_param
			      && v.second->type
			      && unalias (v.second->type)->kind == TK_PTR
			      && !generic_typed.count (v.first);
      }
  DECL_ARGUMENTS (fndecl) = parms;

  /* The body.  */
  fc.push_scope ();
  fc.fn_body_stmts = &f->decl->body->stmts;
  fc.has_fn_defers = registers_fn_defers (f->decl->body);
  begin_before_vinit (fc, f);
  if (f->noreturn)
    check_noreturn_body (fc, f->decl);
  if (find_attr (f->decl->attrs, "_naked")
      || find_attr (f->decl->attrs, "naked"))
    {
      bool some = false;
      if (!only_asm_p (fc, f->decl->body, &some))
	stricter_rule (f->decl->loc, Upstream::none, "a naked function can "
		       "only have %<asm%> blocks, as it has no stack frame");
      else if (!some && !find_attr (f->decl->attrs, "unsafe"))
	stricter_rule (f->decl->loc, Upstream::none, "a naked function needs "
		       "an %<asm%> block, as it does not return by itself");
    }
  begin_recover (fc, f->decl->body);
  lower_stmts (fc, f->decl->body->stmts, 0);
  check_labels (fc);
  check_missing_return (fc, f->decl, f->ret, false);
  fc.pop_scope ();

  tree body = fc.pop_stmts ();
  body = finish_fn_defers (fc, body);
  body = finish_recover (fc, body, f->ret);
  /* `fn main` falls off the end; other functions should not, but make
     the end well defined.  */
  if (f->ret && f->ret->kind != TK_VOID
      && (f->ret->kind == TK_OPTION || f->ret->kind == TK_RESULT))
    {
      if (unalias (f->ret->elem)->kind == TK_VOID)
	{
	  /* `fn f() ! { ... }` may fall off the end: success.  */
	  Value ok = wrap_option (fc, Value (NULL_TREE, bt.void_), f->ret,
				  UNKNOWN_LOCATION);
	  append_to_statement_list_force (build_return (fc, ok.t), &body);
	}
    }
  fc.pop_scope ();
  heap_locals = saved_heap;
  borrowed_locals = saved_borrowed;
  finish_function (fndecl, body, fc.vars);
  /* As with the official compiler, an exported function has its V symbol
     too.  */
  if (!f->v_symbol.empty () && f->v_symbol != f->symbol
      && !f->generic_of && TREE_PUBLIC (fndecl))
    {
      tree name = get_identifier (f->v_symbol.c_str ());
      tree alias = build_decl (DECL_SOURCE_LOCATION (fndecl), FUNCTION_DECL,
			       name, TREE_TYPE (fndecl));
      TREE_PUBLIC (alias) = 1;
      TREE_STATIC (alias) = 1;
      DECL_EXTERNAL (alias) = 0;
      DECL_CONTEXT (alias) = DECL_CONTEXT (fndecl);
      SET_DECL_ASSEMBLER_NAME (alias, name);
      cgraph_node::create_same_body_alias (alias, fndecl);
    }
}

tree
build_return (FnCtx &fc, tree val)
{
  if (!val || TREE_TYPE (TREE_TYPE (fc.fndecl)) == void_type_node)
    {
      if (val && TREE_SIDE_EFFECTS (val))
	{
	  tree l = alloc_stmt_list ();
	  append_to_statement_list_force (val, &l);
	  append_to_statement_list_force (build1 (RETURN_EXPR,
						  void_type_node, NULL_TREE),
					  &l);
	  return l;
	}
      return build1 (RETURN_EXPR, void_type_node, NULL_TREE);
    }
  tree res = DECL_RESULT (fc.fndecl);
  tree rt_ = TREE_TYPE (res);
  if (TREE_TYPE (val) != rt_
      && TYPE_MAIN_VARIANT (TREE_TYPE (val)) != TYPE_MAIN_VARIANT (rt_))
    {
      if (AGGREGATE_TYPE_P (rt_) || AGGREGATE_TYPE_P (TREE_TYPE (val)))
	{
	  if (!laid_out_alike_p (TREE_TYPE (val), rt_))
	    return build_empty_stmt (input_location);
	  val = fold_build1 (VIEW_CONVERT_EXPR, rt_, val);
	}
      else
	val = fold_convert (rt_, val);
    }
  return build1 (RETURN_EXPR, void_type_node,
		 build2 (MODIFY_EXPR, rt_, res, val));
}

/* ---------------------------------------------------------------------
   Statements.  */

/* Lower the block B, the body of a loop if LOOP.  */

tree
lower_block (FnCtx &fc, Block *b, bool loop)
{
  fc.push_stmts ();
  fc.push_scope ();
  fc.scopes.back ().is_block = true;
  fc.scopes.back ().is_loop = loop;
  if (b)
    lower_stmts (fc, b->stmts, 0);
  fc.pop_scope ();
  return fc.pop_stmts ();
}


/* ---------------------------------------------------------------------
   Panic recovery.  A function whose defers call recover() gets two
   flags: UNWINDING, set by an exception cleanup around the code each
   defer protects, so that a defer knows whether a panic runs it, and
   RECOVERED, set when its recover() stops the panic.  An exception
   cleanup around the whole body then returns the zero value instead of
   letting the panic go on.  Panics unwind with the GCC unwinder (see
   libv/runtime/panic.c), which runs the defers as cleanups.  */

static bool expr_walk (Expr *e, bool in_defer);
static bool block_walk (Block *b, bool in_defer);
/* The walks look for a defer(fn) block rather than for recover().  */
static bool walk_for_fn_defer;

static bool
stmt_walk (Stmt *s, bool in_defer)
{
  if (!s)
    return false;
  if (s->kind == S_DEFER)
    return walk_for_fn_defer ? s->fn_scope : block_walk (s->body, true);
  for (auto *e : s->lhs)
    if (expr_walk (e, in_defer))
      return true;
  for (auto *e : s->rhs)
    if (expr_walk (e, in_defer))
      return true;
  return expr_walk (s->expr, in_defer) || expr_walk (s->msg, in_defer)
	 || stmt_walk (s->init, in_defer) || stmt_walk (s->post, in_defer)
	 || block_walk (s->body, in_defer)
	 || stmt_walk (s->else_stmt, in_defer);
}

static bool
block_walk (Block *b, bool in_defer)
{
  if (!b)
    return false;
  for (auto *s : b->stmts)
    if (stmt_walk (s, in_defer))
      return true;
  return false;
}

/* Whether E contains, in a defer, a call of recover().  Function literals
   are separate functions.  */

static bool
expr_walk (Expr *e, bool in_defer)
{
  if (!e)
    return false;
  if (e->kind == E_FN_LIT || e->kind == E_LAMBDA)
    return false;
  if (in_defer && e->kind == E_CALL && e->a && e->a->kind == E_IDENT
      && e->a->name == "recover" && e->a->mod.empty ())
    return true;
  if (expr_walk (e->a, in_defer) || expr_walk (e->b, in_defer)
      || expr_walk (e->c, in_defer) || block_walk (e->block, in_defer))
    return true;
  for (auto *x : e->args)
    if (expr_walk (x, in_defer))
      return true;
  for (auto *x : e->rargs)
    if (expr_walk (x, in_defer))
      return true;
  for (auto &br : e->ifs)
    if (expr_walk (br.cond, in_defer) || block_walk (br.body, in_defer))
      return true;
  for (auto &br : e->matches)
    {
      for (auto *p : br.patterns)
	if (expr_walk (p, in_defer))
	  return true;
      if (block_walk (br.body, in_defer))
	return true;
    }
  for (auto &br : e->selects)
    if (stmt_walk (br.stmt, in_defer) || expr_walk (br.timeout, in_defer)
	|| block_walk (br.body, in_defer))
      return true;
  return false;
}

bool
defers_have_recover (Block *b)
{
  return block_walk (b, false);
}

bool
registers_fn_defers (Block *b)
{
  walk_for_fn_defer = true;
  bool r = block_walk (b, false);
  walk_for_fn_defer = false;
  return r;
}

/* Prepare FC for a function whose body is BODY.  */

void
begin_recover (FnCtx &fc, Block *body)
{
  if (!flag_exceptions || !defers_have_recover (body))
    return;
  fc.recover_fn = true;
  fc.unwinding_var = fc.make_var (boolean_type_node);
  fc.recovered_var = fc.make_var (boolean_type_node);
  fc.entry_panic_var = fc.make_var (ptr_type_node);
  fc.add (build2 (MODIFY_EXPR, ptr_type_node, fc.entry_panic_var,
		  build_call_n (rt ("__v_panic_current"), 0)));
  fc.add (build2 (MODIFY_EXPR, boolean_type_node, fc.unwinding_var,
		  boolean_false_node));
  fc.add (build2 (MODIFY_EXPR, boolean_type_node, fc.recovered_var,
		  boolean_false_node));
}

/* REST protected by a defer: mark the panics that unwind through it.  */

static tree
mark_unwinding (FnCtx &fc, tree rest)
{
  if (!fc.recover_fn)
    return rest;
  /* The handler of a TRY_CATCH_EXPR that falls off its end continues
     after it, as a catch would: resume the unwinding explicitly.  */
  tree handler = alloc_stmt_list ();
  append_to_statement_list_force (build2 (MODIFY_EXPR, boolean_type_node,
					  fc.unwinding_var,
					  boolean_true_node), &handler);
  append_to_statement_list_force (build_call_n (rt ("__v_panic_resume"), 0),
				  &handler);
  return build2 (TRY_CATCH_EXPR, void_type_node, rest, handler);
}

/* As with the official compiler, a defer(fn) block runs when the function
   returns, once for each time that it was registered, the last one of the
   source first, and all of them run before the defers of the body itself.
   Each runs although one before it, or another run of its own, panics.  */

tree
finish_fn_defers (FnCtx &fc, tree body)
{
  if (fc.fn_defers.empty ())
    return body;
  std::vector<FnCtx::FnDefer *> order;
  for (int fn_scope = 1; fn_scope >= 0; fn_scope--)
    for (size_t i = fc.fn_defers.size (); i-- > 0;)
      if (fc.fn_defers[i].fn_scope == (fn_scope != 0))
	order.push_back (&fc.fn_defers[i]);
  tree fin = NULL_TREE;
  for (size_t i = order.size (); i-- > 0;)
    {
      FnCtx::FnDefer &d = *order[i];
      tree type = TREE_TYPE (d.count);
      tree top = local_label (fc), end = local_label (fc);
      tree run = alloc_stmt_list ();
      /* A block that is registered several times catches its panics, and
	 lets the last one go on after its runs.  Nothing is caught unless
	 the program recovers from panics, whose run time is else not linked:
	 the reference to it is a weak one.  */
      bool catches = d.fn_scope && flag_exceptions;
      tree panicked = catches ? fc.make_var (boolean_type_node) : NULL_TREE;
      if (catches)
	{
	  tree handler = alloc_stmt_list ();
	  if (fc.recover_fn)
	    append_to_statement_list_force
	      (build2 (MODIFY_EXPR, boolean_type_node, fc.unwinding_var,
		       boolean_true_node), &handler);
	  append_to_statement_list_force
	    (build2 (MODIFY_EXPR, boolean_type_node, panicked,
		     boolean_true_node), &handler);
	  append_to_statement_list_force (goto_label (top), &handler);
	  d.body = build2 (TRY_CATCH_EXPR, void_type_node, d.body, handler);
	  append_to_statement_list_force
	    (build2 (MODIFY_EXPR, boolean_type_node, panicked,
		     boolean_false_node), &run);
	}
      append_to_statement_list_force (label_stmt (top), &run);
      append_to_statement_list_force
	(build3 (COND_EXPR, void_type_node,
		 build2 (EQ_EXPR, boolean_type_node, d.count,
			 build_zero_cst (type)),
		 goto_label (end), build_empty_stmt (UNKNOWN_LOCATION)),
	 &run);
      append_to_statement_list_force
	(build2 (MODIFY_EXPR, type, d.count,
		 build2 (MINUS_EXPR, type, d.count, build_one_cst (type))),
	 &run);
      append_to_statement_list_force (d.body, &run);
      append_to_statement_list_force (goto_label (top), &run);
      append_to_statement_list_force (label_stmt (end), &run);
      if (catches)
	{
	  tree resume = rt ("__v_panic_resume");
	  if (!DECL_WEAK (resume))
	    declare_weak (resume);
	  append_to_statement_list_force
	    (build3 (COND_EXPR, void_type_node, panicked,
		     build_call_n (resume, 0),
		     build_empty_stmt (UNKNOWN_LOCATION)), &run);
	}
      fin = fin ? build2 (TRY_FINALLY_EXPR, void_type_node,
			  mark_unwinding (fc, run), fin) : run;
    }
  tree init = alloc_stmt_list ();
  for (auto &d : fc.fn_defers)
    append_to_statement_list_force
      (build2 (MODIFY_EXPR, TREE_TYPE (d.count), d.count,
	       build_zero_cst (TREE_TYPE (d.count))), &init);
  append_to_statement_list_force (build2 (TRY_FINALLY_EXPR, void_type_node,
					  mark_unwinding (fc, body), fin),
				  &init);
  return init;
}

/* Wrap the lowered BODY of a function returning RET.  */

tree
finish_recover (FnCtx &fc, tree body, VType *ret)
{
  if (!fc.recover_fn)
    return body;
  tree handler = alloc_stmt_list ();
  append_to_statement_list_force (build_call_n (rt ("__v_panic_end"), 1,
						fc.entry_panic_var),
				  &handler);
  tree zero = NULL_TREE;
  std::string field;
  location_t loc = DECL_SOURCE_LOCATION (fc.fndecl);
  /* The function then returns the zero value of its result.  */
  if (const char *kind = null_in_zero (ret, &field, true))
    stricter_rule (loc, Upstream::none, "a function that recovers from "
		   "panics cannot return %qs, as it then returns its zero "
		   "value, which holds a null %s; return an option instead",
		   type_name (ret).c_str (), kind);
  if (fc.fn && fc.fn->noreturn)
    {
      stricter_rule (loc, Upstream::none, "a %<@[noreturn]%> function cannot "
		     "recover from panics, as it then returns");
      TREE_THIS_VOLATILE (fc.fndecl) = 0;
    }
  if (ret && unalias (ret)->kind != TK_VOID)
    zero = build_zero_cst (gcc_type (ret));
  append_to_statement_list_force (build_return (fc, zero), &handler);
  /* A defer that recovered a panic may have raised another one since, which
     goes on.  */
  tree stopped = build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
			 fc.recovered_var,
			 build_call_n (rt ("__v_panic_recovered"), 0));
  tree cond = build3 (COND_EXPR, void_type_node, stopped, handler,
		      build_call_n (rt ("__v_panic_resume"), 0));
  return build2 (TRY_CATCH_EXPR, void_type_node, body, cond);
}

/* As with the official compiler, a function that returns a reference, or an
   option or a result of one, returns the address of the variable, the field
   or the element X of the type that it refers to.  RET is what it returns.
   Of a local variable or a constant it is that of a copy.  No value where X
   is none of these, as that of a map is not.  */

static Value
returned_place (FnCtx &fc, Expr *x, VType *ret)
{
  VType *p = ret ? unalias (ret) : nullptr;
  if (p && (p->kind == TK_OPTION || p->kind == TK_RESULT) && p->elem)
    p = unalias (p->elem);
  Expr *sx = strip_parens (x);
  if (!p || p->kind != TK_PTR || !p->elem || !sx
      || (sx->kind != E_IDENT && sx->kind != E_SELECTOR
	  && sx->kind != E_INDEX)
      || is_slice_expr (sx))
    return Value ();
  VType *t = expr_type_quiet (fc, sx);
  if (!t || unalias (t) != unalias (p->elem) || unalias (t)->kind == TK_PTR)
    return Value ();
  Expr *root = sx;
  while (root && (root->kind == E_SELECTOR || root->kind == E_INDEX
		  || root->kind == E_PAREN))
    {
      if (root->kind == E_INDEX)
	{
	  VType *bt_ = expr_type_quiet (fc, root->a);
	  while (bt_ && unalias (bt_)->kind == TK_PTR)
	    bt_ = unalias (bt_)->elem;
	  if (!bt_ || (unalias (bt_)->kind != TK_ARRAY
		       && unalias (bt_)->kind != TK_FIXED))
	    return Value ();
	}
      root = root->a;
    }
  LocalVar *lv = root && root->kind == E_IDENT ? fc.lookup_var (root->name)
		 : nullptr;
  /* The name of a `mut` parameter refers to the caller's value.  */
  if (sx == root && lv && (lv->is_mut_param || lv->captured_ref))
    return Value ();
  Value v;
  {
    OtherPlaces others (fc);
    fc.lvalue_for_read = true;
    v = sx == root && lv ? lower_expr (fc, sx) : lower_lvalue (fc, sx);
  }
  if (!v.ok ())
    return v;
  tree base = v.lvalue ? get_base_address (v.t) : NULL_TREE;
  if ((sx == root && lv) || !base
      || (DECL_P (base) && (TREE_READONLY (base) || !is_global_var (base)))
      || (!flag_v_issue_compatible && fc.unsafe_depth == 0
	  && (v.held_in || unaligned_place_p (v.t))))
    return heap_box (fc, v);
  v_mark_addressable (v.t);
  return Value (build_fold_addr_expr (v.t), ptr_to (v.type));
}

/* As with the official compiler, the name of a variable declared `mut` that
   holds a reference gives a copy of what it refers to where the function
   returns that type, and so do all references among SEVERAL values, those
   for a result of the type and those in generic functions.  Report any other
   reference, also where an option of the type is returned.  X is the returned
   expression, V its value and RET what the function returns there.  */

static Value
returned_reference (FnCtx &fc, Expr *x, Value v, VType *ret, bool several)
{
  VType *vu = v.ok () && v.type ? unalias (v.type) : nullptr;
  VType *p = ret ? unalias (ret) : nullptr;
  bool result = p && p->kind == TK_RESULT;
  if (p && (p->kind == TK_OPTION || result) && p->elem)
    p = unalias (p->elem);
  if (!vu || !p || vu->kind != TK_PTR || !vu->elem || p->kind == TK_PTR
      || p->kind == TK_VOIDPTR || p->kind == TK_IFACE)
    return v;
  if (unalias (vu->elem) != p
      && !(p->kind == TK_SUM && sum_variant_index (p, vu->elem) >= 0
	   && sum_variant_index (p, v.type) < 0))
    return v;
  std::string path;
  LocalVar *lv = x->kind == E_IDENT ? fc.lookup_var (x->name) : nullptr;
  if (several || result || !fc.subst.empty () || (lv && lv->is_mut)
      || (expr_path (strip_parens (x), path) && fc.find_cast (path)))
    {
      v = deref (v);
      v.lvalue = false;
      return v;
    }
  error_at (x->loc, "cannot use %qs as %qs in return value",
	    v.type->name.c_str (), ret->name.c_str ());
  return error_value ();
}

/* End the casts that assignments in the statements before ended, in
   scopes inside the current one, or make them weak.  */

static void
apply_ended_casts (FnCtx &fc)
{
  if (fc.scopes.empty ())
    return;
  std::vector<std::string> paths, weaker;
  paths.swap (fc.scopes.back ().end_after);
  weaker.swap (fc.scopes.back ().weaken_after);
  for (auto &p : paths)
    end_casts_path (fc, p, true);
  for (auto &p : weaker)
    {
      bool any = false;
      for (auto &sc : fc.scopes)
	for (auto &c : sc.casts)
	  if (c.path == p && !c.weakened && c.from
	      && (unalias (c.from)->kind == TK_SUM
		  || unalias (c.from)->kind == TK_OPTION))
	    any = c.weakened = true;
      if (any)
	fc.scopes.back ().weakened.push_back (p);
    }
}

/* End the smart casts that the calls of the statement before ended (see
   invalidate_casts): those that the current block is made for, or that a
   statement of it made, but not those of a match.  */

static void
end_called_casts (FnCtx &fc)
{
  for (auto &e : fc.cast_ends)
    for (size_t si = fc.scopes.size (); si-- > 0;)
      {
	if (fc.scopes[si].is_block && si + 1 < fc.scopes.size ())
	  break;
	auto &casts = fc.scopes[si].casts;
	const std::string &path = e.first;
	for (size_t i = casts.size (); i-- > 0;)
	  {
	    const std::string &p = casts[i].path;
	    bool inside = p.size () > path.size ()
			  && p.compare (0, path.size (), path) == 0
			  && (p[path.size ()] == '.'
			      || p[path.size ()] == '[');
	    if (!casts[i].of_match && (inside || (e.second && p == path)))
	      casts.erase (casts.begin () + i);
	  }
      }
}

/* Lower S, a statement of the current block.  */

static void
lower_block_stmt (FnCtx &fc, Stmt *s)
{
  std::vector<std::pair<std::string, bool> > outer;
  outer.swap (fc.cast_ends);
  lower_stmt (fc, s);
  end_called_casts (fc);
  /* A loop is like the statements of its body.  */
  if (!fc.scopes.empty () && fc.scopes.back ().is_loop)
    outer.insert (outer.end (), fc.cast_ends.begin (), fc.cast_ends.end ());
  fc.cast_ends.swap (outer);
}

/* Forgets what the calls of an expression end, outside the block that the
   expression is the value of.  */

class InnerCastEnds
{
public:
  InnerCastEnds (FnCtx &fc) : fc (fc) { outer.swap (fc.cast_ends); }
  ~InnerCastEnds () { outer.swap (fc.cast_ends); }

private:
  FnCtx &fc;
  std::vector<std::pair<std::string, bool> > outer;
};

/* A walk over the expressions and statements under one: ON_EXPR and
   ON_STMT tell for each whether to go on into it (WALK_IN), to pass over
   what is in it (WALK_OVER), or to stop the walk (WALK_STOP), which then
   returns false.  The bodies of function literals are walked into only
   where ON_EXPR goes on into them.  */

enum WalkStep { WALK_IN, WALK_OVER, WALK_STOP };

struct AstWalk
{
  std::function<WalkStep (Expr *)> on_expr;
  std::function<WalkStep (Stmt *)> on_stmt;
  /* For a statement of a block, before ON_STMT: the statements of the
     block and the index of the statement in them.  */
  std::function<WalkStep (const std::vector<Stmt *> &, size_t)> on_list_stmt;

  bool
  block (Block *b)
  {
    if (b)
      for (size_t i = 0; i < b->stmts.size (); i++)
	if (!list_stmt (b->stmts, i))
	  return false;
    return true;
  }

  bool
  list_stmt (const std::vector<Stmt *> &l, size_t i)
  {
    WalkStep w = on_list_stmt ? on_list_stmt (l, i) : WALK_IN;
    if (w != WALK_IN)
      return w == WALK_OVER;
    return stmt (l[i]);
  }

  bool
  stmt (Stmt *s)
  {
    if (!s)
      return true;
    WalkStep w = on_stmt ? on_stmt (s) : WALK_IN;
    if (w != WALK_IN)
      return w == WALK_OVER;
    for (Expr *x : s->lhs)
      if (!expr (x))
	return false;
    for (Expr *x : s->rhs)
      if (!expr (x))
	return false;
    return expr (s->expr) && expr (s->msg) && stmt (s->init)
	   && stmt (s->post) && block (s->body) && stmt (s->else_stmt);
  }

  bool
  expr (Expr *e)
  {
    if (!e)
      return true;
    WalkStep w = on_expr ? on_expr (e) : WALK_IN;
    if (w != WALK_IN)
      return w == WALK_OVER;
    if (!expr (e->a) || !expr (e->b) || !expr (e->c) || !block (e->block))
      return false;
    for (Expr *x : e->args)
      if (!expr (x))
	return false;
    for (Expr *x : e->rargs)
      if (!expr (x))
	return false;
    for (IfBranch &b : e->ifs)
      if (!expr (b.cond) || !block (b.body))
	return false;
    for (MatchBranch &b : e->matches)
      {
	for (Expr *x : b.patterns)
	  if (!expr (x))
	    return false;
	if (!block (b.body))
	  return false;
      }
    for (SelectBranch &b : e->selects)
      if (!stmt (b.stmt) || !expr (b.timeout) || !block (b.body))
	return false;
    if (e->kind == E_FN_LIT && e->fn && !block (e->fn->body))
      return false;
    return true;
  }
};

/* Whether NAME appears anywhere in E or S, function literals included, as a
   variable, a capture, a parameter or a loop variable; assembly and C text
   count as mentioning everything.  */

static bool
name_mentioned (Expr *e, Stmt *s, const std::string &name)
{
  AstWalk w;
  w.on_expr = [&] (Expr *x) {
    if (x->kind == E_IDENT && x->name == name)
      return WALK_STOP;
    for (const std::string &n : x->names)
      if (n == name)
	return WALK_STOP;
    if (x->kind == E_FN_LIT && x->fn)
      {
	for (const Capture &c : x->fn->captures)
	  if (c.name == name)
	    return WALK_STOP;
	for (const Param &p : x->fn->sig.params)
	  if (p.name == name)
	    return WALK_STOP;
      }
    return WALK_IN;
  };
  w.on_stmt = [&] (Stmt *x) {
    if (x->kind == S_ASM || x->kind == S_HASH || x->key_var == name
	|| x->val_var == name)
      return WALK_STOP;
    return WALK_IN;
  };
  return !(w.expr (e) && w.stmt (s));
}

/* Whether S, after the declaration of the closure NAME in its block, only
   ever calls it directly, so that nothing keeps the closure when the block
   ends: any other use of the name, and any function literal, lambda, thread
   or defer that mentions it, may keep it.  */

static bool
closure_only_called (Stmt *s, const std::string &name)
{
  std::set<Expr *> callees;
  AstWalk w;
  w.on_expr = [&] (Expr *x) {
    if (x->kind == E_FN_LIT || x->kind == E_LAMBDA || x->kind == E_SPAWN)
      return name_mentioned (x, nullptr, name) ? WALK_STOP : WALK_OVER;
    if (x->kind == E_CALL && x->a && x->a->kind == E_IDENT
	&& x->a->name == name && x->a->mod.empty ())
      callees.insert (x->a);
    if (x->kind == E_IDENT && x->name == name && !callees.count (x))
      return WALK_STOP;
    for (const std::string &n : x->names)
      if (n == name)
	return WALK_STOP;
    return WALK_IN;
  };
  w.on_stmt = [&] (Stmt *x) {
    if (x->kind == S_DEFER)
      return name_mentioned (nullptr, x, name) ? WALK_STOP : WALK_OVER;
    if (x->kind == S_GOTO || x->kind == S_LABEL || x->kind == S_ASM
	|| x->kind == S_HASH || x->key_var == name || x->val_var == name)
      return WALK_STOP;
    return WALK_IN;
  };
  return w.stmt (s);
}

/* Whether the statements STMTS of a function have a goto or a label, which
   could reach the end of a block without its declarations.  */

static bool
has_goto_p (const std::vector<Stmt *> &stmts)
{
  AstWalk w;
  w.on_expr = [&] (Expr *x) {
    return x->kind == E_FN_LIT ? WALK_OVER : WALK_IN;
  };
  w.on_stmt = [&] (Stmt *x) {
    return x->kind == S_GOTO || x->kind == S_LABEL ? WALK_STOP : WALK_IN;
  };
  for (Stmt *s : stmts)
    if (!w.stmt (s))
      return true;
  return false;
}

/* Whether the function body of FC has a goto or a label, for each function
   once.  */

static bool
fn_has_goto (FnCtx &fc)
{
  static const std::vector<Stmt *> *known_for;
  static bool known;
  if (known_for != fc.fn_body_stmts)
    {
      known_for = fc.fn_body_stmts;
      known = has_goto_p (*fc.fn_body_stmts);
    }
  return known;
}

/* The value that the block B gives, or null.  */

static Expr *
block_tail (Block *b)
{
  if (!b || b->stmts.empty () || !b->stmts.back ()
      || b->stmts.back ()->kind != S_EXPR)
    return nullptr;
  return b->stmts.back ()->expr;
}

static bool exclusive_closure_call_p (FnCtx &fc, Expr *e);

/* Adds to SITES the expressions in E, a value that a place takes as a
   whole, that make the closure that is its value, and returns whether E is
   one that the official compiler takes to make a closure
   (expr_allocates_fresh_runtime_closure): a function literal that
   captures, a method used as a value unless METHODS is false, a call of a
   function that returns a closure that nothing else has (with FC; see
   exclusive_closure_fn_p), and an if, match or unsafe block that gives one
   in each of its branches.  A selector that names a field makes no closure
   at run time, and a literal that captures only what is known at compile
   time makes no thunk.  */

static bool
fresh_closure_sites (FnCtx *fc, Expr *e, std::vector<Expr *> &sites,
		     bool methods = true)
{
  if (!e)
    return false;
  std::vector<Expr *> found;
  switch (e->kind)
    {
    case E_PAREN:
      return fresh_closure_sites (fc, e->a, sites, methods);
    case E_FN_LIT:
      if (!e->fn || e->fn->captures.empty ())
	return false;
      sites.push_back (e);
      return true;
    case E_SELECTOR:
      if (!methods || !e->a)
	return false;
      sites.push_back (e);
      return true;
    case E_CALL:
      if (!fc || !exclusive_closure_call_p (*fc, e))
	return false;
      sites.push_back (e);
      return true;
    case E_IF:
      if (e->ifs.empty () || e->ifs.back ().cond)
	return false;
      for (IfBranch &b : e->ifs)
	if (!fresh_closure_sites (fc, block_tail (b.body), found, methods))
	  return false;
      break;
    case E_MATCH:
      if (e->matches.empty ())
	return false;
      for (MatchBranch &b : e->matches)
	if (!fresh_closure_sites (fc, block_tail (b.body), found, methods))
	  return false;
      break;
    case E_UNSAFE:
      if (!fresh_closure_sites (fc, block_tail (e->block), found, methods))
	return false;
      break;
    default:
      return false;
    }
  sites.insert (sites.end (), found.begin (), found.end ());
  return true;
}

/* Whether E makes a closure that nothing else has, whichever it makes: as
   fresh_closure_sites, but no selector, which may read a field.  */

bool
fresh_closure_value_p (FnCtx &fc, Expr *e)
{
  std::vector<Expr *> sites;
  return closure_thunks_p () && fresh_closure_sites (&fc, e, sites, false);
}

/* Whether the function F returns, on each of its returns, a closure that it
   makes there and that nothing else has, as the official compiler proves
   before it releases what a call of it gives
   (fn_decl_exclusively_returns_fresh_closure): each return gives a function
   literal (see fresh_closure_value_p), or a local that one such is given to
   once and that nothing but the returns names.  A defer could keep what is
   returned, with $res.  */

bool
exclusive_closure_fn_p (FnInfo *f)
{
  static std::map<FnDecl *, bool> known;
  FnDecl *fd = f ? f->decl : nullptr;
  if (!fd || !fd->body || fd->is_c || fd->is_method
      || !fd->generic_params.empty () || !closure_thunks_p ())
    return false;
  auto it = known.find (fd);
  if (it != known.end ())
    return it->second;
  bool &ok = known[fd];
  std::vector<Stmt *> returns;
  std::map<std::string, int> bound;
  std::map<std::string, Expr *> fresh;
  for (const Param &p : fd->sig.params)
    bound[p.name]++;
  AstWalk w;
  w.on_expr = [&] (Expr *x) {
    return x->kind == E_FN_LIT || x->kind == E_LAMBDA ? WALK_OVER : WALK_IN;
  };
  w.on_stmt = [&] (Stmt *x) {
    if (x->kind == S_DEFER || x->kind == S_GOTO || x->kind == S_LABEL
	|| x->kind == S_ASM || x->kind == S_HASH)
      return WALK_STOP;
    if (x->kind == S_RETURN)
      returns.push_back (x);
    if (x->kind == S_DECL)
      for (size_t j = 0; j < x->lhs.size (); j++)
	if (x->lhs[j] && x->lhs[j]->kind == E_IDENT)
	  {
	    const std::string &n = x->lhs[j]->name;
	    bound[n]++;
	    std::vector<Expr *> g;
	    if (x->lhs.size () == 1 && x->rhs.size () == 1
		&& fresh_closure_sites (nullptr, x->rhs[0], g, false)
		&& !name_mentioned (x->rhs[0], nullptr, n))
	      fresh[n] = x->rhs[0];
	  }
    if (!x->key_var.empty ())
      bound[x->key_var]++;
    if (!x->val_var.empty ())
      bound[x->val_var]++;
    return WALK_IN;
  };
  if (!w.block (fd->body) || returns.empty ())
    return ok = false;
  for (Stmt *r : returns)
    {
      std::vector<Expr *> g;
      if (r->rhs.size () != 1)
	return ok = false;
      if (fresh_closure_sites (nullptr, r->rhs[0], g, false))
	continue;
      Expr *v = strip_parens (r->rhs[0]);
      if (!v || v->kind != E_IDENT || !v->mod.empty ()
	  || bound[v->name] != 1 || !fresh.count (v->name))
	return ok = false;
      const std::string name = v->name;
      AstWalk u;
      u.on_expr = [&] (Expr *x) {
	if (x->kind == E_FN_LIT || x->kind == E_LAMBDA)
	  return name_mentioned (x, nullptr, name) ? WALK_STOP : WALK_OVER;
	if (x->kind == E_IDENT && x->name == name)
	  return WALK_STOP;
	for (const std::string &n : x->names)
	  if (n == name)
	    return WALK_STOP;
	return WALK_IN;
      };
      u.on_stmt = [&] (Stmt *x) {
	if (x->kind == S_RETURN && x->rhs.size () == 1)
	  {
	    Expr *y = strip_parens (x->rhs[0]);
	    if (y && y->kind == E_IDENT && y->name == name)
	      return WALK_OVER;
	  }
	if (x->kind == S_DECL && x->lhs.size () == 1 && x->lhs[0]
	    && x->lhs[0]->kind == E_IDENT && x->lhs[0]->name == name)
	  return x->rhs.size () == 1 && fresh[name] == x->rhs[0]
		 ? WALK_OVER : WALK_STOP;
	if (x->kind == S_ASM || x->kind == S_HASH || x->key_var == name
	    || x->val_var == name)
	  return WALK_STOP;
	return WALK_IN;
      };
      if (!u.block (fd->body))
	return ok = false;
    }
  return ok = true;
}

/* Whether E calls a function that returns a closure that nothing else has,
   by its name.  */

static bool
exclusive_closure_call_p (FnCtx &fc, Expr *e)
{
  Expr *c = e->a;
  if (!c || c->kind != E_IDENT || !c->mod.empty () || !c->targs.empty ()
      || fc.lookup_var (c->name))
    return false;
  return exclusive_closure_fn_p (find_fn_named (fc, c->name));
}

/* A variable that keeps the closure that one of the expressions SITES
   makes, null until then.  */

static tree
closure_site_var (FnCtx &fc, const std::vector<Expr *> &sites)
{
  tree v = fc.tmp (ptr_type_node);
  fc.add (build2 (MODIFY_EXPR, ptr_type_node, v, null_pointer_node));
  for (Expr *x : sites)
    fc.closure_sites[x] = v;
  return v;
}

static tree
release_closure (tree v)
{
  return build_call_n (rt ("__v_closure_release"), 1, v);
}

tree
called_closure_var (FnCtx &fc, Expr *e, std::vector<Expr *> &sites)
{
  /* The closure that the call E calls, which it alone has, made where it is
     called, as the official compiler releases one once the call returns
     (finish_immediate_closure_call): a function literal, a method used as
     a value in parentheses, an if or match that gives one, or what a
     function that returns one that nothing else has gives.  The variable
     that keeps it, set before the call and released after it, with the
     expressions that make it in SITES; or null.  */
  Expr *c = e->a;
  if (!c || !closure_thunks_p ()
      || (c->kind != E_PAREN && c->kind != E_FN_LIT && c->kind != E_IF
	  && c->kind != E_MATCH && c->kind != E_CALL))
    return NULL_TREE;
  std::vector<Expr *> g;
  if (!fresh_closure_sites (&fc, c, g))
    return NULL_TREE;
  sites = g;
  tree v = closure_site_var (fc, g);
  fc.after_call.push_back (release_closure (v));
  return v;
}

/* A local that releases the closures that it holds when its block ends,
   as the official compiler releases them
   (mark_local_closure_cleanup_decls): a variable of a function type that
   is given a closure that it makes, or a struct, array or map that a
   literal makes (or a struct that `&` of one does), which its declaration
   and the statements of its block after that make closures for and store
   them in; or a struct that is no literal, in whose fields those
   statements store closures.  A release of a closure that is still called would make two
   share a thunk, so a local only releases its closures where all that its
   block does with it can be told to keep them in it (see
   owner_keeps_closures).  */

struct ClosureOwner
{
  std::string name;
  Expr *init = nullptr;
  VType *type = nullptr;
  bool is_fn = false;
  /* Whether its value is a literal, which made its arrays and maps.  */
  bool literal = true;
  /* The closures that the declaration makes, each list those of one place,
     with the literals and indexes that the place is in, and the variables
     that keep their thunks, null where the place takes no function.  */
  std::vector<std::vector<Expr *> > init_sites;
  std::vector<std::vector<std::pair<Expr *, size_t> > > init_places;
  std::vector<tree> init_vars;
  /* Those that the statements of its block store in it, each with whether
     they are in an array or map, and the field path of that.  */
  std::vector<std::vector<Expr *> > later_sites;
  std::vector<std::pair<bool, std::vector<std::string> > > later_containers;
  /* The assignments of the variable of a function type.  */
  std::vector<Stmt *> overwrites;
  bool aliased = false;
  /* The field paths that the block assigns to.  */
  std::vector<std::vector<std::string> > assigned;
};

/* Adds to O the closures that the literal V of its declaration makes and
   stores in its fields, elements and map values, of which PLACE has the
   literals and indexes on the way.  */

static void
lit_closure_sites (FnCtx &fc, ClosureOwner &o, Expr *v,
		   std::vector<std::pair<Expr *, size_t> > &place)
{
  v = strip_parens (v);
  if (!v)
    return;
  std::vector<Expr *> *values;
  if (v->kind == E_STRUCT_INIT || v->kind == E_ARRAY_LIT)
    values = &v->args;
  else if (v->kind == E_MAP_LIT)
    values = &v->rargs;
  else
    return;
  for (size_t j = 0; j < values->size (); j++)
    {
      Expr *x = (*values)[j];
      if (!x || x->kind == E_SPREAD)
	continue;
      place.push_back ({ v, j });
      std::vector<Expr *> g;
      if (fresh_closure_sites (&fc, x, g))
	{
	  o.init_sites.push_back (g);
	  o.init_places.push_back (place);
	}
      else
	lit_closure_sites (fc, o, x, place);
      place.pop_back ();
    }
}

/* The type of the place that PLACE leads to in a value of type T, through
   a reference at its start only where ROOT_REF; or null.  */

static VType *
lit_place_type (VType *t,
		const std::vector<std::pair<Expr *, size_t> > &place,
		bool root_ref)
{
  for (size_t k = 0; k < place.size (); k++)
    {
      VType *u = t ? unalias (t) : nullptr;
      if (u && u->kind == TK_PTR && k == 0 && root_ref)
	u = u->elem ? unalias (u->elem) : nullptr;
      if (!u)
	return nullptr;
      Expr *v = place[k].first;
      size_t j = place[k].second;
      t = nullptr;
      if (v->kind == E_STRUCT_INIT && u->kind == TK_STRUCT)
	{
	  resolve_struct (u);
	  if (!u->st)
	    return nullptr;
	  std::string name
	    = v->positional ? (j < u->st->fields.size ()
			       ? u->st->fields[j].name : std::string ())
	      : j < v->names.size () ? v->names[j] : std::string ();
	  for (FieldInfo &f : u->st->fields)
	    if (f.name == name)
	      t = f.type;
	}
      else if (v->kind == E_ARRAY_LIT
	       && (u->kind == TK_ARRAY || u->kind == TK_FIXED))
	t = u->elem;
      else if (v->kind == E_MAP_LIT && u->kind == TK_MAP)
	t = u->elem2;
    }
  return t;
}

/* The local that E is a place in, through fields and elements, or null.  */

static Expr *
owner_place_root (Expr *e)
{
  while (e)
    if (e->kind == E_IDENT)
      return e->mod.empty () && e->targs.empty () ? e : nullptr;
    else if ((e->kind == E_SELECTOR && e->targs.empty ())
	     || (e->kind == E_INDEX && !e->flag && e->b
		 && e->b->kind != E_RANGE))
      e = e->a;
    else
      return nullptr;
  return nullptr;
}

static bool
owner_place_p (const ClosureOwner &o, Expr *e)
{
  Expr *r = owner_place_root (e);
  return r && r->name == o.name;
}

/* The type of the place E in the local of O, through the fields of structs
   (not those that embedded ones promote), elements, and the lengths and
   capacities of arrays, maps and strings; null for anything else, a method
   among them.  */

static VType *
owner_place_type (const ClosureOwner &o, Expr *e)
{
  if (e->kind == E_IDENT)
    return o.type;
  VType *b = owner_place_type (o, e->a);
  VType *u = b ? unalias (b) : nullptr;
  if (u && u->kind == TK_PTR)
    u = u->elem ? unalias (u->elem) : nullptr;
  if (!u)
    return nullptr;
  if (e->kind == E_INDEX)
    switch (u->kind)
      {
      case TK_ARRAY:
      case TK_FIXED:
	return u->elem;
      case TK_MAP:
	return u->elem2;
      case TK_STRING:
	return bt.u8;
      default:
	return nullptr;
      }
  if (u->kind == TK_STRUCT)
    {
      resolve_struct (u);
      if (u->st)
	for (FieldInfo &f : u->st->fields)
	  if (f.name == e->name)
	    return f.type;
      return nullptr;
    }
  if ((e->name == "len"
       && (u->kind == TK_ARRAY || u->kind == TK_FIXED || u->kind == TK_MAP
	   || u->kind == TK_STRING))
      || (e->name == "cap" && u->kind == TK_ARRAY))
    return bt.int_;
  return nullptr;
}

/* Whether the selector E names a method of what it is in, or something
   that is no field of it.  */

static bool
owner_method_p (const ClosureOwner &o, Expr *e)
{
  if (e->kind != E_SELECTOR)
    return false;
  VType *b = owner_place_type (o, e->a);
  VType *u = b ? unalias (b) : nullptr;
  if (u && u->kind == TK_PTR)
    u = u->elem ? unalias (u->elem) : nullptr;
  return !u || find_method (u, e->name, nullptr);
}

/* Whether a value of type T may hold a closure of the local's, which a
   copy of it would copy: references hold none, as nothing stores one
   through them (see owned_closure_place).  */

static bool
may_hold_closure (VType *t, std::set<VType *> &seen)
{
  if (!t)
    return true;
  t = unalias (t);
  if (!t)
    return true;
  if (!seen.insert (t).second)
    return false;
  switch (t->kind)
    {
    case TK_BOOL: case TK_INT: case TK_FLOAT: case TK_INT_LIT:
    case TK_FLOAT_LIT: case TK_STRING: case TK_ENUM: case TK_VOID:
    case TK_NIL: case TK_NONE: case TK_PTR: case TK_VOIDPTR: case TK_THREAD:
      return false;
    case TK_STRUCT:
      resolve_struct (t);
      if (!t->st)
	return true;
      for (FieldInfo &f : t->st->fields)
	if (may_hold_closure (f.type, seen))
	  return true;
      return false;
    case TK_ARRAY: case TK_FIXED: case TK_OPTION: case TK_RESULT:
    case TK_CHAN: case TK_SHARED:
      return may_hold_closure (t->elem, seen);
    case TK_MAP:
      return may_hold_closure (t->elem, seen)
	     || may_hold_closure (t->elem2, seen);
    case TK_TUPLE: case TK_SUM:
      if (t->elems.empty ())
	return true;
      for (VType *x : t->elems)
	if (may_hold_closure (x, seen))
	  return true;
      return false;
    default:
      return true;
    }
}

static bool
may_hold_closure (VType *t)
{
  std::set<VType *> seen;
  return may_hold_closure (t, seen);
}

/* Whether a closure stored in the place P of the local of O (or in a new
   element of the array P, where APPEND) is in storage that the local alone
   has: its fields and fixed arrays, those of the struct that `&` of its
   literal made, and the elements of one of its arrays or maps, which
   HAS_CONTAINER tells and CONTAINER gets the field path of; that has to be
   one that its literal made (see owner_container_fresh).  */

static bool
owned_closure_place (const ClosureOwner &o, Expr *p, bool append,
		     bool &has_container, std::vector<std::string> &container)
{
  std::vector<Expr *> steps;
  for (Expr *x = p; x->kind != E_IDENT; x = x->a)
    steps.insert (steps.begin (), x);
  std::vector<std::string> fields;
  bool only_fields = true;
  has_container = false;
  Expr *init = strip_parens (o.init);
  VType *t = o.type;
  for (size_t k = 0; k <= steps.size (); k++)
    {
      VType *u = t ? unalias (t) : nullptr;
      if (u && u->kind == TK_PTR && k == 0 && init->kind == E_PREFIX)
	u = u->elem ? unalias (u->elem) : nullptr;
      if (!u)
	return false;
      if (k == steps.size ())
	{
	  if (!append)
	    return true;
	  if (u->kind != TK_ARRAY || has_container || !only_fields)
	    return false;
	  has_container = true;
	  container = fields;
	  return true;
	}
      Expr *x = steps[k];
      if (x->kind == E_SELECTOR)
	{
	  if (u->kind != TK_STRUCT)
	    return false;
	  fields.push_back (x->name);
	}
      else if (u->kind == TK_FIXED)
	only_fields = false;
      else if ((u->kind == TK_ARRAY
		|| (u->kind == TK_MAP && k + 1 == steps.size ()))
	       && !has_container && only_fields)
	{
	  has_container = true;
	  container = fields;
	}
      else
	return false;
      t = owner_place_type (o, x);
    }
  return true;
}

/* Whether the array or map at the field path PATH of the local of O is
   one that the literal of its declaration made: a literal for it, or a
   field of no default that the literal leaves out.  */

static bool
owner_container_fresh (const ClosureOwner &o,
		       const std::vector<std::string> &path)
{
  Expr *v = strip_parens (o.init);
  VType *t = o.type ? unalias (o.type) : nullptr;
  if (v && v->kind == E_PREFIX)
    {
      v = strip_parens (v->a);
      t = t && t->kind == TK_PTR && t->elem ? unalias (t->elem) : nullptr;
    }
  for (size_t k = 0; k < path.size (); k++)
    {
      if (!v || !t || v->kind != E_STRUCT_INIT || t->kind != TK_STRUCT)
	return false;
      resolve_struct (t);
      if (!t->st)
	return false;
      const FieldInfo *f = nullptr;
      size_t index = 0;
      for (size_t j = 0; j < t->st->fields.size (); j++)
	if (t->st->fields[j].name == path[k])
	  {
	    f = &t->st->fields[j];
	    index = j;
	    break;
	  }
      if (!f)
	return false;
      Expr *given = nullptr;
      if (v->positional)
	given = index < v->args.size () ? v->args[index] : nullptr;
      else
	for (size_t j = 0; j < v->names.size () && j < v->args.size (); j++)
	  if (v->names[j] == path[k])
	    given = v->args[j];
      if (!given)
	return !v->c && !f->def && k + 1 == path.size ();
      v = strip_parens (given);
      t = f->type ? unalias (f->type) : nullptr;
    }
  return v && (v->kind == E_ARRAY_LIT || v->kind == E_ARRAY_INIT
	       || v->kind == E_MAP_LIT);
}

/* Whether the statements STMTS from FROM on, the rest of the block of the
   local of O after its declaration, keep the closures that it holds in it,
   as the official compiler proves before it releases them
   (local_closure_binding_escapes, local_closure_field_binding_escapes):
   they call them, read what holds none, assign to its places, append to
   its arrays, and declare locals of its functions that they only call; but
   do nothing else with the local, nor with anything of it that may hold a
   closure.  Gathers the closures that the statements of the block store in
   it, and the assignments of a function variable.  */

static bool
owner_keeps_closures (FnCtx &fc, ClosureOwner &o,
		      const std::vector<Stmt *> &stmts, size_t from)
{
  std::set<Expr *> allowed, receivers;
  AstWalk w;
  /* The indexes in the place P, which are any expressions.  */
  auto indexes = [&] (Expr *p) {
    for (; p && p->kind != E_IDENT; p = p->a)
      if (p->kind == E_INDEX && !w.expr (p->b))
	return false;
    return true;
  };
  w.on_expr = [&] (Expr *x) {
    if (x->kind == E_FN_LIT || x->kind == E_LAMBDA || x->kind == E_SPAWN)
      return name_mentioned (x, nullptr, o.name) ? WALK_STOP : WALK_OVER;
    if (owner_place_p (o, x))
      {
	bool ok = allowed.count (x);
	if (!ok && receivers.count (x))
	  ok = !may_hold_closure (owner_place_type (o, x->a));
	else if (!ok)
	  ok = !owner_method_p (o, x)
	       && !may_hold_closure (owner_place_type (o, x));
	return ok && indexes (x) ? WALK_OVER : WALK_STOP;
      }
    if (x->kind == E_CALL && x->a && owner_place_p (o, x->a))
      {
	VType *t = owner_place_type (o, x->a);
	if (t && unalias (t)->kind == TK_FN && !owner_method_p (o, x->a))
	  allowed.insert (x->a);
	else if (x->a->kind == E_SELECTOR)
	  receivers.insert (x->a);
      }
    if (x->kind == E_INFIX && x->op == T_SHL && x->a
	&& owner_place_p (o, x->a))
      {
	VType *t = owner_place_type (o, x->a);
	if (t && unalias (t)->kind == TK_ARRAY)
	  allowed.insert (x->a);
      }
    return WALK_IN;
  };
  w.on_stmt = [&] (Stmt *x) {
    if (x->kind == S_DEFER)
      return name_mentioned (nullptr, x, o.name) ? WALK_STOP : WALK_OVER;
    if (x->kind == S_GOTO || x->kind == S_LABEL || x->kind == S_ASM
	|| x->kind == S_HASH || x->key_var == o.name || x->val_var == o.name)
      return WALK_STOP;
    if (x->kind == S_ASSIGN)
      for (Expr *l : x->lhs)
	if (l && l->kind != E_IDENT && owner_place_p (o, l))
	  {
	    allowed.insert (l);
	    std::vector<std::string> path;
	    bool fields = true;
	    for (Expr *y = l; y->kind != E_IDENT; y = y->a)
	      if (y->kind == E_SELECTOR)
		path.insert (path.begin (), y->name);
	      else
		fields = false;
	    if (fields)
	      o.assigned.push_back (path);
	  }
    return WALK_IN;
  };
  w.on_list_stmt = [&] (const std::vector<Stmt *> &l, size_t k) {
    Stmt *x = l[k];
    bool top = &l == &stmts;
    if (x->kind == S_ASSIGN && x->op == T_ASSIGN && x->lhs.size () == 1
	&& x->rhs.size () == 1 && x->lhs[0] && x->rhs[0]
	&& owner_place_p (o, x->lhs[0]))
      {
	Expr *p = x->lhs[0];
	if (p->kind == E_IDENT)
	  {
	    if (!o.is_fn)
	      return WALK_STOP;
	    o.overwrites.push_back (x);
	    allowed.insert (p);
	  }
	else if (top)
	  {
	    std::vector<Expr *> g;
	    VType *t = owner_place_type (o, p);
	    bool has_container;
	    std::vector<std::string> container;
	    if (t && unalias (t)->kind == TK_FN
		&& owned_closure_place (o, p, false, has_container, container)
		&& fresh_closure_sites (&fc, x->rhs[0], g))
	      {
		o.later_sites.push_back (g);
		o.later_containers.push_back ({ has_container, container });
	      }
	  }
	return WALK_IN;
      }
    if (top && x->kind == S_EXPR && x->expr && x->expr->kind == E_INFIX
	&& x->expr->op == T_SHL && x->expr->a
	&& owner_place_p (o, x->expr->a))
      {
	Expr *p = x->expr->a;
	VType *t = owner_place_type (o, p);
	VType *u = t ? unalias (t) : nullptr;
	bool has_container;
	std::vector<std::string> container;
	if (u && u->kind == TK_ARRAY && u->elem
	    && unalias (u->elem)->kind == TK_FN
	    && owned_closure_place (o, p, true, has_container, container))
	  {
	    Expr *v = strip_parens (x->expr->b);
	    std::vector<Expr *> g;
	    if (fresh_closure_sites (&fc, v, g))
	      {
		o.later_sites.push_back (g);
		o.later_containers.push_back ({ true, container });
	      }
	    else if (v && v->kind == E_ARRAY_LIT)
	      for (Expr *y : v->args)
		{
		  std::vector<Expr *> h;
		  if (y && y->kind != E_SPREAD
		      && fresh_closure_sites (&fc, y, h))
		    {
		      o.later_sites.push_back (h);
		      o.later_containers.push_back ({ true, container });
		    }
		}
	  }
	return WALK_IN;
      }
    if (x->kind == S_DECL && x->lhs.size () == 1 && x->rhs.size () == 1
	&& !x->is_static && !x->is_volatile && x->lhs[0] && x->rhs[0]
	&& x->lhs[0]->kind == E_IDENT && x->lhs[0]->mod.empty ()
	&& x->lhs[0]->name != "_" && x->lhs[0]->name != o.name
	&& !x->lhs[0]->is_shared && !x->lhs[0]->is_atomic
	&& owner_place_p (o, x->rhs[0]))
      {
	/* A local that is given one of its closures and only calls it.  */
	VType *t = owner_place_type (o, x->rhs[0]);
	if (t && unalias (t)->kind == TK_FN && !owner_method_p (o, x->rhs[0]))
	  {
	    for (size_t j = k + 1; j < l.size (); j++)
	      if (!closure_only_called (l[j], x->lhs[0]->name))
		return WALK_STOP;
	    o.aliased = true;
	    return indexes (x->rhs[0]) ? WALK_OVER : WALK_STOP;
	  }
      }
    return WALK_IN;
  };
  for (size_t k = from; k < stmts.size (); k++)
    if (!w.list_stmt (stmts, k))
      return false;
  /* A local that a new closure replaces the one of releases that at once,
     which a local that it was given to would still call.  */
  if (o.is_fn && o.aliased && !o.overwrites.empty ())
    return false;
  /* The closures stored in an array or map that may not be the one that
     the literal made, as the block may have replaced it, are not the
     local's alone.  */
  for (size_t k = o.later_sites.size (); k-- > 0;)
    {
      auto &c = o.later_containers[k];
      bool own = !c.first || owner_container_fresh (o, c.second);
      if (own && c.first)
	for (auto &a : o.assigned)
	  if (a.size () <= c.second.size ()
	      && std::equal (a.begin (), a.end (), c.second.begin ()))
	    own = false;
      if (!own)
	{
	  o.later_sites.erase (o.later_sites.begin () + k);
	  o.later_containers.erase (o.later_containers.begin () + k);
	}
    }
  return true;
}

/* Whether a statement of STMTS after I stores a closure that it makes in a
   place of the local NAME, which needs to be no literal to release it.  */

static bool
later_closure_store_p (FnCtx &fc, const std::vector<Stmt *> &stmts,
		       size_t i, const std::string &name)
{
  for (size_t k = i + 1; k < stmts.size (); k++)
    {
      Stmt *x = stmts[k];
      std::vector<Expr *> g;
      if (x->kind == S_ASSIGN && x->op == T_ASSIGN && x->lhs.size () == 1
	  && x->rhs.size () == 1 && x->lhs[0] && x->lhs[0]->kind != E_IDENT)
	{
	  Expr *r = owner_place_root (x->lhs[0]);
	  if (r && r->name == name && fresh_closure_sites (&fc, x->rhs[0], g))
	    return true;
	}
    }
  return false;
}

/* The locals that the declaration STMTS[I] makes, which may release their
   closures when their block ends, with the closures that it makes for them
   (see ClosureOwner).  */

static std::vector<ClosureOwner>
closure_owners (FnCtx &fc, const std::vector<Stmt *> &stmts, size_t i)
{
  Stmt *s = stmts[i];
  std::vector<ClosureOwner> r;
  if (s->kind != S_DECL || s->is_static || s->is_volatile
      || !closure_thunks_p () || !fc.fn_body_stmts
      || s->lhs.size () != s->rhs.size ())
    return r;
  for (size_t j = 0; j < s->lhs.size (); j++)
    {
      Expr *l = s->lhs[j], *v = s->rhs[j];
      if (!l || !v || l->kind != E_IDENT || l->name == "_"
	  || !l->mod.empty () || l->is_shared || l->is_atomic
	  || name_mentioned (v, nullptr, l->name))
	continue;
      ClosureOwner o;
      o.name = l->name;
      o.init = v;
      std::vector<Expr *> g;
      Expr *a = strip_parens (v);
      if (fresh_closure_sites (&fc, v, g))
	{
	  o.is_fn = true;
	  o.init_sites.push_back (g);
	  o.init_places.push_back ({});
	}
      else if (a->kind == E_STRUCT_INIT || a->kind == E_ARRAY_LIT
	       || a->kind == E_ARRAY_INIT || a->kind == E_MAP_LIT
	       || (a->kind == E_PREFIX && a->op == T_AMP && a->a
		   && strip_parens (a->a)->kind == E_STRUCT_INIT))
	{
	  std::vector<std::pair<Expr *, size_t> > place;
	  lit_closure_sites (fc, o, a->kind == E_PREFIX ? a->a : a, place);
	}
      else if (later_closure_store_p (fc, stmts, i, o.name))
	o.literal = false;
      else
	continue;
      r.push_back (o);
    }
  if (!r.empty () && fn_has_goto (fc))
    r.clear ();
  return r;
}

/* Whether O, its declaration lowered, is a local that releases the
   closures that it holds when its block ends, which the rest of its block,
   STMTS after I, keeps in it.  */

static bool
closure_owner_ok (FnCtx &fc, ClosureOwner &o,
		  const std::vector<Stmt *> &stmts, size_t i)
{
  LocalVar *lv = fc.lookup_var (o.name);
  if (!lv || !lv->type || lv->is_shared)
    return false;
  o.type = lv->type;
  VType *u = unalias (o.type);
  /* What a selector or a call gives may be a struct.  */
  if (o.is_fn && u->kind != TK_FN
      && later_closure_store_p (fc, stmts, i, o.name))
    {
      o.is_fn = false;
      o.literal = false;
      for (tree &v : o.init_vars)
	v = NULL_TREE;
      o.init_places.assign (o.init_vars.size (), {});
    }
  if (o.is_fn ? u->kind != TK_FN : !may_hold_closure (o.type))
    return false;
  /* A struct or fixed array of its own, unlike a reference: not one of a
     @[heap] type, which may refer to what another holds, nor one that lives
     on the heap.  */
  if (!o.literal
      && ((u->kind != TK_STRUCT && u->kind != TK_FIXED) || lv->is_ref
	  || (u->kind == TK_STRUCT && (resolve_struct (u), !u->st
				       || u->st->is_heap))))
    return false;
  if (!o.is_fn && o.literal)
    {
      bool root_ref = strip_parens (o.init)->kind == E_PREFIX;
      if (root_ref != (u->kind == TK_PTR))
	return false;
      /* Only the closures that places of functions take: in those of
	 interfaces and the like, they are no thunks that a read could
	 give.  */
      for (size_t k = 0; k < o.init_places.size (); k++)
	{
	  VType *t = lit_place_type (o.type, o.init_places[k], root_ref);
	  if (!t || unalias (t)->kind != TK_FN)
	    o.init_vars[k] = NULL_TREE;
	}
    }
  return owner_keeps_closures (fc, o, stmts, i + 1);
}

void
lower_stmts (FnCtx &fc, const std::vector<Stmt *> &stmts, size_t from)
{
  for (size_t i = from; i < stmts.size (); i++)
    {
      apply_ended_casts (fc);
      Stmt *s = stmts[i];
      /* The assignment of a new closure to a variable that releases the
	 one that it held, once it has the new one.  */
      auto ow = fc.closure_overwrites.find (s);
      if (ow != fc.closure_overwrites.end ())
	{
	  tree own = ow->second.first, made = ow->second.second;
	  fc.add (build2 (MODIFY_EXPR, ptr_type_node, made,
			  null_pointer_node));
	  lower_block_stmt (fc, s);
	  fc.add (release_closure (own));
	  fc.add (build2 (MODIFY_EXPR, ptr_type_node, own, made));
	  fc.add (build2 (MODIFY_EXPR, ptr_type_node, made,
			  null_pointer_node));
	  if (s == fc.before_vinit_end)
	    fc.before_vinit = false;
	  continue;
	}
      /* As with the official compiler, a closure that is made to be
	 dropped is released at once.  */
      std::vector<Expr *> dropped;
      if (s->kind == S_ASSIGN && s->op == T_ASSIGN && s->lhs.size () == 1
	  && s->rhs.size () == 1 && s->lhs[0] && s->lhs[0]->kind == E_IDENT
	  && s->lhs[0]->name == "_" && closure_thunks_p ()
	  && fresh_closure_sites (&fc, s->rhs[0], dropped))
	{
	  tree v = closure_site_var (fc, dropped);
	  lower_block_stmt (fc, s);
	  for (Expr *x : dropped)
	    fc.closure_sites.erase (x);
	  fc.add (release_closure (v));
	  if (s == fc.before_vinit_end)
	    fc.before_vinit = false;
	  continue;
	}
      /* The closures that a local holds, which the rest of its block keeps
	 in it, are released when the block ends, however it ends.  */
      if (s->kind == S_DECL && s != fc.value_stmt)
	{
	  std::vector<ClosureOwner> owners = closure_owners (fc, stmts, i);
	  for (ClosureOwner &o : owners)
	    for (auto &g : o.init_sites)
	      o.init_vars.push_back (closure_site_var (fc, g));
	  lower_block_stmt (fc, s);
	  if (s == fc.before_vinit_end)
	    fc.before_vinit = false;
	  std::vector<tree> owned;
	  std::vector<Expr *> sites;
	  std::vector<Stmt *> overwrites;
	  for (ClosureOwner &o : owners)
	    {
	      for (auto &g : o.init_sites)
		for (Expr *x : g)
		  fc.closure_sites.erase (x);
	      if (!closure_owner_ok (fc, o, stmts, i))
		continue;
	      for (tree v : o.init_vars)
		if (v)
		  owned.push_back (v);
	      for (auto &g : o.later_sites)
		{
		  owned.push_back (closure_site_var (fc, g));
		  sites.insert (sites.end (), g.begin (), g.end ());
		}
	      for (Stmt *a : o.overwrites)
		{
		  std::vector<Expr *> g;
		  fresh_closure_sites (&fc, a->rhs[0], g);
		  tree v = closure_site_var (fc, g);
		  sites.insert (sites.end (), g.begin (), g.end ());
		  fc.closure_overwrites[a] = { o.init_vars[0], v };
		  overwrites.push_back (a);
		}
	    }
	  if (owned.empty ())
	    continue;
	  fc.push_stmts ();
	  lower_stmts (fc, stmts, i + 1);
	  tree rest = fc.pop_stmts ();
	  for (Expr *x : sites)
	    fc.closure_sites.erase (x);
	  for (Stmt *a : overwrites)
	    fc.closure_overwrites.erase (a);
	  fc.push_stmts ();
	  for (tree v : owned)
	    fc.add (release_closure (v));
	  tree fin = fc.pop_stmts ();
	  fc.add (build2 (TRY_FINALLY_EXPR, void_type_node, rest, fin));
	  return;
	}
      if (s->kind == S_DEFER)
	{
	  bool saved = fc.in_defer;
	  fc.in_defer = true;
	  tree fin = lower_block (fc, s->body);
	  fc.in_defer = saved;
	  if (fc.has_fn_defers
	      && (s->fn_scope || &stmts == fc.fn_body_stmts))
	    {
	      tree count = fc.make_var (v_int_type ());
	      fc.add (build2 (MODIFY_EXPR, v_int_type (), count,
			      build2 (PLUS_EXPR, v_int_type (), count,
				      build_one_cst (v_int_type ()))));
	      fc.fn_defers.push_back ({ count, fin, s->fn_scope });
	      continue;
	    }
	  fc.push_stmts ();
	  lower_stmts (fc, stmts, i + 1);
	  tree rest = mark_unwinding (fc, fc.pop_stmts ());
	  fc.add (build2 (TRY_FINALLY_EXPR, void_type_node, rest, fin));
	  return;
	}
      if (s == fc.value_stmt && fc.value_out)
	{
	  /* The value of the block, which its defers run after.  */
	  fc.value_stmt = nullptr;
	  Expr *e = s->expr;
	  VType *ex = fc.value_expected;
	  Value v;
	  if (s->kind == S_BLOCK)
	    {
	      /* A final unsafe block: its value.  */
	      fc.unsafe_depth++;
	      v = lower_block_value (fc, s->body, ex, true);
	      fc.unsafe_depth--;
	    }
	  else
	    v = e->kind == E_IF ? lower_if (fc, e, ex, false)
		: e->kind == E_MATCH ? lower_match (fc, e, ex, false)
		: lower_expr (fc, e, ex);
	  if (v.noreturn || (v.type && v.type->kind == TK_VOID))
	    {
	      if (v.t && v.t != error_mark_node)
		fc.add (v.t);
	      Value r;
	      r.type = bt.void_;
	      r.noreturn = v.noreturn;
	      v = r;
	    }
	  else if (v.ok () && v.t && !TREE_CONSTANT (v.t)
		   && v.type->kind != TK_NONE && v.type->kind != TK_NIL)
	    {
	      tree t = fc.tmp (TREE_TYPE (v.t));
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (t), t, v.t));
	      v.t = t;
	      v.lvalue = false;
	    }
	  *fc.value_out = v;
	  continue;
	}
      lower_block_stmt (fc, s);
      if (s == fc.before_vinit_end)
	fc.before_vinit = false;
    }
}

/* Report the jumps to labels that the function, all lowered, does not
   have.  */

void
check_labels (FnCtx &fc)
{
  for (auto &g : fc.gotos)
    if (!fc.placed_labels.count (g.first))
      error_at (g.second, "unknown label %qs", g.first.c_str ());
}

static bool lower_shared_map_stmt (FnCtx &fc, Stmt *s);

/* Whether S, the last statement of a block, changes a place rather than
   giving the block a value: `x++`, `x--` and appending to an array.  */

static bool
changes_place_p (FnCtx &fc, Stmt *s)
{
  Expr *e = s->expr;
  if (!e || s->kind != S_EXPR)
    return false;
  if (e->kind == E_POSTFIX || e->kind == E_CALL)
    return true;
  if (e->kind != E_INFIX || e->op != T_SHL)
    return false;
  VType *t = expr_type_quiet (fc, e->a);
  while (t && unalias (t)->kind == TK_PTR)
    t = unalias (t)->elem;
  return t && unalias (t)->kind == TK_ARRAY;
}

/* Report the statement E, whose value V nothing uses, as the official
   compiler does: where it can only be a mistake.  Literals are warned of.  */

static bool
refuse_unused_value (FnCtx &fc, Expr *e, const Value &v)
{
  Expr *x = strip_parens (e);
  if (fc.discard || translated_code (fc) || !fc.subst.empty () || !v.type
      || v.type->kind == TK_VOID || v.noreturn)
    return false;
  switch (x->kind)
    {
    case E_CALL: case E_OR: case E_SPAWN: case E_DUMP: case E_IF: case E_MATCH:
    case E_LOCK: case E_SELECT: case E_FN_LIT: case E_LAMBDA: case E_UNSAFE:
    case E_INT: case E_FLOAT: case E_STRING: case E_CHAR: case E_BOOL:
      return false;
    case E_POSTFIX:
      return false;
    case E_TUPLE:
      {
	/* The last part of a loop.  */
	bool changes = true;
	for (Expr *p : x->args)
	  changes &= strip_parens (p)->kind == E_POSTFIX;
	if (changes)
	  return false;
	break;
      }
    case E_PREFIX:
      if (x->op == T_ARROW && !fc.loops.empty ())
	return false;
      break;
    case E_INFIX:
      if (x->op == T_ARROW || x->op == T_SHL || x->op == T_SHR
	  || x->op == T_USHR)
	return false;
      break;
    case E_IDENT:
      error_at (x->loc, "%qs evaluated but not used", x->name.c_str ());
      return true;
    default:
      break;
    }
  error_at (x->loc, "expression evaluated but not used");
  return true;
}

/* Whether X has a block that gives its value.  */

static bool
has_value_block (Expr *x)
{
  return x->kind == E_OR || x->kind == E_LOCK || x->kind == E_UNSAFE;
}

/* Lower a block whose last expression statement is its value, which nothing
   uses with UNUSED.  */

Value
lower_block_value (FnCtx &fc, Block *b, VType *expected, bool push_scope,
		   bool unused)
{
  unused |= expected && expected->kind == TK_VOID;
  Value result;
  result.type = bt.void_;
  InnerCastEnds inner (fc);
  if (push_scope || fc.scopes.empty ())
    fc.push_scope ();
  fc.scopes.back ().is_block = true;
  if (!b || b->stmts.empty ())
    {
      if (push_scope)
	fc.pop_scope ();
      return result;
    }
  size_t n = b->stmts.size ();
  Stmt *last = b->stmts[n - 1];
  bool has_defer = false;
  for (auto *s : b->stmts)
    if (s->kind == S_DEFER)
      has_defer = true;
  /* A block ending in a `$if` statement where a value is wanted has the
     value of the branch that it selects: lower it as a `$if` expression.  */
  if (last->kind == S_COMPTIME_IF && !unused)
    {
      Expr *ce = new_expr (E_IF, last->loc);
      ce->is_comptime = true;
      for (Stmt *c = last; c; c = c->else_stmt)
	{
	  IfBranch br;
	  br.cond = c->kind == S_COMPTIME_IF ? c->expr : nullptr;
	  br.body = c->body;
	  br.loc = c->loc;
	  ce->ifs.push_back (br);
	  if (c->kind != S_COMPTIME_IF)
	    break;
	}
      Stmt *es = new Stmt ();
      es->kind = S_EXPR;
      es->loc = last->loc;
      es->expr = ce;
      Block *nb = new Block (*b);
      nb->stmts.back () = es;
      if (push_scope)
	fc.pop_scope ();
      return lower_block_value (fc, nb, expected, push_scope);
    }
  /* A block ending in an unsafe block has the value of that block, as
     one ending in an unsafe expression does.  */
  if (last->kind == S_BLOCK && last->is_unsafe && !has_defer)
    {
      for (size_t i = 0; i + 1 < n; i++)
	{
	  apply_ended_casts (fc);
	  lower_block_stmt (fc, b->stmts[i]);
	}
      apply_ended_casts (fc);
      fc.unsafe_depth++;
      Value v = lower_block_value (fc, last->body, expected, true, unused);
      fc.unsafe_depth--;
      v.unsafe_value = true;
      if (push_scope)
	fc.pop_scope ();
      return v;
    }
  /* Where no value is wanted, a final `if` or `match` is a statement.  */
  bool stmt_if = last->kind == S_EXPR && unused && last->expr
		 && (last->expr->kind == E_IF || last->expr->kind == E_MATCH);
  /* A block with defers gives the value of its last expression, or
     unsafe block, which its defers run after, as with the official
     compiler.  */
  if (has_defer && !stmt_if
      && ((last->kind == S_EXPR && last->expr)
	  || (last->kind == S_BLOCK && last->is_unsafe))
      && !unused)
    {
      Stmt *saved_stmt = fc.value_stmt;
      Value *saved_out = fc.value_out;
      VType *saved_expected = fc.value_expected;
      Value out;
      out.type = bt.void_;
      fc.value_stmt = last;
      fc.value_out = &out;
      fc.value_expected = expected;
      lower_stmts (fc, b->stmts, 0);
      fc.value_stmt = saved_stmt;
      fc.value_out = saved_out;
      fc.value_expected = saved_expected;
      if (push_scope)
	fc.pop_scope ();
      return out;
    }
  if (last->kind != S_EXPR || has_defer || stmt_if)
    {
      lower_stmts (fc, b->stmts, 0);
      if (push_scope)
	fc.pop_scope ();
      /* A block ending in return/break/continue/panic does not produce a
	 value.  */
      if (last->kind == S_RETURN || last->kind == S_BREAK
	  || last->kind == S_CONTINUE || last->kind == S_GOTO)
	result.noreturn = true;
      return result;
    }
  for (size_t i = 0; i + 1 < n; i++)
    {
      apply_ended_casts (fc);
      lower_block_stmt (fc, b->stmts[i]);
    }
  apply_ended_casts (fc);
  Expr *e = last->expr;
  Value v;
  if (e->kind == E_IF)
    v = lower_if (fc, e, expected, false);
  else if (e->kind == E_MATCH)
    v = lower_match (fc, e, expected, false);
  /* One that locks the shared map or array that it changes by itself.  */
  else if (changes_place_p (fc, last) && lower_shared_map_stmt (fc, last))
    v = result;
  else
    {
      Expr *saved = fc.unused_value;
      if (unused && has_value_block (e))
	fc.unused_value = e;
      v = lower_expr (fc, e, expected);
      fc.unused_value = saved;
    }
  if (push_scope)
    fc.pop_scope ();
  if (v.noreturn || (v.type && v.type->kind == TK_VOID))
    {
      if (v.t && v.t != error_mark_node)
	fc.add (v.t);
      Value r;
      r.type = bt.void_;
      r.noreturn = v.noreturn;
      return r;
    }
  return v;
}

static LoopInfo *
find_loop (FnCtx &fc, const std::string &label, location_t loc)
{
  if (fc.loops.empty ())
    {
      error_at (loc, "%<break%> or %<continue%> outside of a loop");
      return nullptr;
    }
  if (label.empty ())
    return &fc.loops.back ();
  for (auto it = fc.loops.rbegin (); it != fc.loops.rend (); ++it)
    if (it->label == label)
      return &*it;
  error_at (loc, "unknown loop label %qs", label.c_str ());
  return nullptr;
}

static void
lower_loop_body (FnCtx &fc, Block *body, tree cont_label)
{
  tree b = lower_block (fc, body, true);
  fc.add (b);
  fc.add (label_stmt (cont_label));
}

static void lower_for_in (FnCtx &fc, Stmt *s);

/* Whether a value of type T holds arrays or maps, whose storage a copy of
   the value shares with it.  */

static bool
holds_shared_storage (VType *t)
{
  VType *u = t ? unalias (t) : nullptr;
  if (!u)
    return false;
  if (u->kind == TK_ARRAY || u->kind == TK_MAP)
    return true;
  if (u->kind == TK_FIXED)
    return u->elem && unalias (u->elem)->kind == TK_PTR;
  if (u->kind == TK_STRUCT && u->st)
    {
      resolve_struct (u);
      for (auto &f : u->st->fields)
	{
	  VType *ft = f.type ? unalias (f.type) : nullptr;
	  if (ft && (ft->kind == TK_ARRAY || ft->kind == TK_MAP))
	    return true;
	}
    }
  return false;
}

/* Whether a mutable variable of type T that RHS initializes shares, as
   the official V compiler takes it, the arrays or maps of an immutable
   value: RHS names an immutable variable or parameter, or a constant.  */

static bool
aliases_immutable_p (FnCtx &fc, Expr *rhs, VType *t)
{
  while (rhs && rhs->kind == E_PAREN)
    rhs = rhs->a;
  if (!rhs || rhs->kind != E_IDENT || !holds_shared_storage (t))
    return false;
  if (LocalVar *lv = fc.lookup_var (rhs->name))
    {
      /* A fixed array that becomes an array is copied: only arrays or
	 maps in its elements are shared.  */
      VType *lu = lv->type ? unalias (lv->type) : nullptr;
      if (lu && lu->kind == TK_FIXED && unalias (t)->kind == TK_ARRAY)
	return !lv->is_mut && lu->elem && holds_shared_storage (lu->elem);
      return !lv->is_mut;
    }
  return fc.mod && find_const (fc.mod, rhs->name);
}

/* The variable of a path of selectors, indexes and parentheses E.  */

static Expr *
path_root (Expr *e)
{
  while (e && (e->kind == E_PAREN || e->kind == E_SELECTOR
	       || e->kind == E_INDEX))
    e = e->a;
  return e && e->kind == E_IDENT ? e : nullptr;
}

/* The variables of the function of FC that may have their fields replaced
   otherwise than by assignments to them: whose address is taken, that are
   given as `mut` arguments, that are or hold the receivers of `mut`
   methods, called or taken as values, or that closures capture.  */

static const std::set<std::string> &
rebind_risky_vars (FnCtx &fc)
{
  if (fc.rebind_risky_known)
    return fc.rebind_risky;
  fc.rebind_risky_known = true;
  std::set<std::string> &out = fc.rebind_risky;
  std::function<void (Expr *)> ex;
  std::function<void (Stmt *)> st;
  std::function<void (Block *)> bl = [&] (Block *b) {
    if (b)
      for (auto *x : b->stmts)
	st (x);
  };
  ex = [&] (Expr *e) {
    if (!e)
      return;
    Expr *r;
    if (((e->kind == E_PREFIX && e->op == T_AMP)
	 || (e->kind == E_SELECTOR && mut_method_name_p (e->name, false)))
	&& (r = path_root (e->a)))
      out.insert (r->name);
    if (e->is_mut && (r = path_root (e)))
      out.insert (r->name);
    if (e->kind == E_FN_LIT && e->fn)
      {
	for (auto &c : e->fn->captures)
	  out.insert (c.name);
	bl (e->fn->body);
      }
    ex (e->a);
    ex (e->b);
    ex (e->c);
    for (auto *x : e->args)
      ex (x);
    for (auto *x : e->rargs)
      ex (x);
    for (auto &br : e->ifs)
      {
	ex (br.cond);
	bl (br.body);
      }
    for (auto &mb : e->matches)
      {
	for (auto *p : mb.patterns)
	  ex (p);
	bl (mb.body);
      }
    for (auto &sb : e->selects)
      {
	st (sb.stmt);
	bl (sb.body);
      }
    bl (e->block);
  };
  st = [&] (Stmt *x) {
    if (!x)
      return;
    for (auto *e : x->lhs)
      ex (e);
    for (auto *e : x->rhs)
      ex (e);
    ex (x->expr);
    ex (x->msg);
    st (x->init);
    st (x->post);
    st (x->else_stmt);
    bl (x->body);
  };
  bl (fc.body);
  return out;
}

/* Whether the block B returns the parameter P as it is, or an element that is
   reached from it, which the official compiler takes for a part of what the
   caller gave, unlike a reference that a field holds.  */

static bool
returns_param_p (Block *b, const std::string &p)
{
  if (!b)
    return false;
  for (Stmt *s : b->stmts)
    {
      if (!s)
	continue;
      if (s->kind == S_RETURN && s->rhs.size () == 1)
	{
	  Expr *e = strip_parens (s->rhs[0]);
	  bool element = false;
	  for (Expr *x = e; x && (x->kind == E_INDEX || x->kind == E_SELECTOR
				  || x->kind == E_PAREN); x = x->a)
	    element |= x->kind == E_INDEX;
	  Expr *root = path_root (e);
	  if (root && root->name == p && (element || root == e))
	    return true;
	}
      for (Stmt *x = s; x; x = x->else_stmt)
	{
	  if (returns_param_p (x->body, p))
	    return true;
	  if (x->expr && x->expr->kind == E_IF)
	    for (auto &br : x->expr->ifs)
	      if (returns_param_p (br.body, p))
		return true;
	  if (x->expr && x->expr->kind == E_MATCH)
	    for (auto &mb : x->expr->matches)
	      if (returns_param_p (mb.body, p))
		return true;
	}
    }
  return false;
}

/* Whether E names an immutable value, or a reference that an immutable variable
   holds if REF: 1, or 2 for a constant.  */

static int
names_immutable_p (FnCtx &fc, Expr *e, bool ref)
{
  e = e ? strip_parens (e) : nullptr;
  if (!ref && e && e->kind == E_PREFIX && e->op == T_AMP && e->a)
    e = strip_parens (e->a);
  if (!e || e->kind != E_IDENT)
    return false;
  if (LocalVar *lv = fc.lookup_var (e->name))
    return !lv->is_mut && !lv->is_shared && lv->type
	   && (!ref || unalias (lv->type)->kind == TK_PTR);
  if (!fc.mod || find_global (fc.mod, e->name))
    return false;
  ConstInfo *c = find_const (fc.mod, e->name);
  return c && (!ref || (c->type && unalias (c->type)->kind == TK_PTR)) ? 2 : 0;
}

/* Whether RHS is a reference to what an immutable variable holds or refers to:
   the variable, or a call that returns what it got of it.  As for
   LocalVar::refs_immutable.  */

static int
refs_immutable_p (FnCtx &fc, Expr *rhs)
{
  bool parens = rhs && rhs->kind == E_PAREN;
  rhs = rhs ? strip_parens (rhs) : nullptr;
  if (!rhs)
    return 0;
  if (rhs->kind != E_CALL || !rhs->a)
    {
      int r = names_immutable_p (fc, rhs, true);
      return r && parens ? 2 : r;
    }
  Expr *callee = strip_parens (rhs->a), *recv = nullptr;
  FnInfo *f = nullptr;
  if (callee->kind == E_IDENT && !fc.lookup_var (callee->name))
    f = find_fn_named (fc, callee->name);
  else if (callee->kind == E_SELECTOR && callee->a)
    {
      recv = callee->a;
      VType *rt = names_immutable_p (fc, recv, false)
		  ? expr_static_type (fc, recv) : nullptr;
      while (rt && unalias (rt)->kind == TK_PTR)
	rt = unalias (rt)->elem;
      f = rt ? find_method (rt, callee->name, nullptr) : nullptr;
    }
  FnDecl *d = !f ? nullptr : f->decl ? f->decl
	      : f->generic_of ? f->generic_of->decl : nullptr;
  if (!d || !d->body || !d->sig.ret || d->sig.ret->kind != TR_PTR)
    return 0;
  if (recv)
    return !d->receiver.is_mut && d->receiver.type
	   && d->receiver.type->kind == TR_PTR
	   && returns_param_p (d->body, d->receiver.name)
	   ? names_immutable_p (fc, recv, false) : 0;
  for (size_t i = 0; i < d->sig.params.size () && i < rhs->args.size (); i++)
    {
      const Param &p = d->sig.params[i];
      if (int r = !p.is_mut && p.type && p.type->kind == TR_PTR
		  ? names_immutable_p (fc, rhs->args[i], false) : 0)
	if (returns_param_p (d->body, p.name))
	  return r;
    }
  return 0;
}

/* The assignment of RHS to LHS ends what a clone that replaced LHS, a
   field of it, or what holds it allowed (see check_alias_write), and if
   RHS is a clone of a map, which LHS, a field of a variable that shares
   the maps of an immutable value, then holds, allows to write into that
   in the code after it, as with the official compiler: in the same loop
   body or defer, if any, and up to the end of the scope of the
   assignment, where nothing could have replaced the field otherwise.  */

static void
note_field_replaced (FnCtx &fc, Expr *lhs, Expr *rhs)
{
  std::string path;
  Expr *root = path_root (lhs);
  if (!root || !expr_path (strip_parens (lhs), path))
    {
      /* An element of a map or an array is no field.  */
      Expr *x = strip_parens (lhs);
      VType *bt_ = x->kind == E_INDEX ? expr_static_type (fc, x->a) : nullptr;
      if (bt_ && (unalias (bt_)->kind == TK_MAP
		  || unalias (bt_)->kind == TK_ARRAY))
	return;
      if (root)
	if (LocalVar *lv = fc.lookup_var (root->name))
	  for (size_t i = fc.detached_fields.size (); i-- > 0;)
	    if (fc.detached_fields[i].var == lv)
	      fc.detached_fields.erase (fc.detached_fields.begin () + i);
      return;
    }
  LocalVar *lv = fc.lookup_var (root->name);
  if (!lv)
    return;
  auto within = [] (const std::string &a, const std::string &b) {
    return a.compare (0, b.size (), b) == 0
	   && (a.size () == b.size () || a[b.size ()] == '.');
  };
  for (size_t i = fc.detached_fields.size (); i-- > 0;)
    if (fc.detached_fields[i].var == lv
	&& (within (fc.detached_fields[i].path, path)
	    || within (path, fc.detached_fields[i].path)))
      fc.detached_fields.erase (fc.detached_fields.begin () + i);
  Expr *r = rhs ? strip_parens (rhs) : nullptr;
  if (!lv->aliases_immutable || strip_parens (lhs)->kind != E_SELECTOR
      || !r || r->kind != E_CALL || !r->args.empty () || !r->a
      || r->a->kind != E_SELECTOR || r->a->name != "clone"
      || rebind_risky_vars (fc).count (root->name))
    return;
  VType *t = expr_static_type (fc, strip_parens (lhs));
  if (!t || unalias (t)->kind != TK_MAP)
    return;
  fc.detached_fields.push_back ({ lv, path, fc.scopes.size (),
				  fc.loops.size (), fc.in_defer });
}

/* Whether the base of the index X, a field of the variable LV, is a map
   that note_field_replaced allows to write into.  */

static bool
field_detached (FnCtx &fc, LocalVar *lv, Expr *x)
{
  std::string path;
  Expr *base = strip_parens (x->a);
  if (base->kind != E_SELECTOR || !expr_path (base, path))
    return false;
  for (auto &d : fc.detached_fields)
    if (d.var == lv && d.path == path && d.loops == fc.loops.size ()
	&& d.in_defer == fc.in_defer)
      return true;
  return false;
}

/* LHS is assigned to, or incremented or decremented if INCREMENT.  As the
   official V compiler does, but for increments, refuse outside unsafe to
   write through a variable that shares the arrays or maps of an immutable
   value into them.  */

void
check_alias_write (FnCtx &fc, Expr *lhs, bool increment)
{
  if (fc.unsafe_depth > 0 || fc.discard)
    return;
  Expr *x = lhs;
  while (x && x->kind == E_PAREN)
    x = x->a;
  if (!x || (x->kind != E_INDEX && x->kind != E_SELECTOR)
      || (x->b && x->b->kind == E_RANGE))
    return;
  Expr *root = x->a;
  while (root && (root->kind == E_PAREN || root->kind == E_SELECTOR
		  || root->kind == E_INDEX))
    root = root->a;
  if (!root)
    return;
  LocalVar *lv = root->kind == E_IDENT ? fc.lookup_var (root->name) : nullptr;
  if (int r = root->kind == E_CALL ? refs_immutable_p (fc, root)
	      : lv ? lv->refs_immutable : 0)
    {
      unsafe_rule (fc, x->loc, increment || r == 2 ? Upstream::none
					      : Upstream::error,
		   "%qs aliases mutable data from an immutable value",
		   expr_to_string (x).c_str ());
      return;
    }
  if (x->kind != E_INDEX || root->kind != E_IDENT)
    return;
  if (!lv || !lv->aliases_immutable || field_detached (fc, lv, x))
    return;
  /* Only through what the copy shares: arrays, maps and references on
     the way to the element; not fixed arrays or structs that it holds,
     which it copied, as with the official compiler.  */
  bool shared = false;
  for (Expr *n = x; n && n != root; n = n->a)
    {
      if (n->kind != E_INDEX && n->kind != E_SELECTOR)
	continue;
      Expr *base = n->a;
      while (base && base->kind == E_PAREN)
	base = base->a;
      VType *bt_ = base ? expr_static_type (fc, base) : nullptr;
      VType *bu = bt_ ? unalias (bt_) : nullptr;
      if (!bu || bu->kind == TK_ARRAY || bu->kind == TK_MAP
	  || bu->kind == TK_PTR)
	{
	  shared = true;
	  break;
	}
    }
  if (shared)
    unsafe_rule (fc, x->a->loc, increment ? Upstream::none : Upstream::error,
		 "%qs aliases mutable data from an immutable value, clone "
		 "it first (or use %<unsafe%>)",
		 expr_to_string (x->a).c_str ());
}

/* As for writes through it, refuse outside unsafe to modify in place the
   elements of RECV, which a variable that shares the arrays or maps of an
   immutable value holds, which the official V compiler allows.  */

void
check_alias_elements (FnCtx &fc, Expr *recv)
{
  if (fc.unsafe_depth > 0 || fc.discard || !recv)
    return;
  Expr *root = recv;
  while (root && (root->kind == E_PAREN || root->kind == E_SELECTOR
		  || root->kind == E_INDEX))
    root = root->a;
  if (!root || root->kind != E_IDENT)
    return;
  LocalVar *lv = fc.lookup_var (root->name);
  if (lv && lv->aliases_immutable)
    unsafe_rule (fc, recv->loc, Upstream::none, "%qs aliases mutable data "
		 "from an immutable value, clone it first (or use "
		 "%<unsafe%>)", expr_to_string (recv).c_str ());
}

/* As with the official compiler, a variable is not declared or assigned
   a reference to a constant, RHS, also in unsafe code, which a field or
   an element may hold.  */

void
check_ref_of_const (FnCtx &fc, Expr *rhs)
{
  rhs = strip_parens (rhs);
  if (!rhs || rhs->kind != E_PREFIX || rhs->op != T_AMP || !rhs->a
      || fc.discard || translated_code (fc))
    return;
  Expr *x = strip_parens (rhs->a);
  if (x->kind == E_IDENT && !fc.lookup_var (x->name) && fc.mod
      && !find_global (fc.mod, x->name) && find_const (fc.mod, x->name))
    error_at (rhs->loc, "cannot have mutable reference to constant %qs",
	      x->name.c_str ());
}

/* As with the official compiler, outside unsafe code a variable is not
   declared with the value X, nor a field of a struct literal given it, that is
   the name of a parameter that refers to a struct, unless that is a @[heap]
   one: what it refers to may be immutable.  */

void
check_ref_param_given (FnCtx &fc, Expr *x)
{
  if (!x || x->kind != E_IDENT || fc.unsafe_depth > 0 || fc.discard
      || translated_code (fc) || !fc.subst.empty ())
    return;
  LocalVar *lv = fc.lookup_var (x->name);
  if (!lv || !lv->ref_param || lv->type->kind != TK_PTR)
    return;
  /* Not the receiver, nor a parameter of a function literal.  */
  FnInfo *f = fc.fn ? fc.fn : fc.enclosing_fn;
  bool param = false;
  if (f && f->decl && (fc.fn || lv->captured))
    for (const Param &p : f->decl->sig.params)
      param |= p.name == x->name;
  VType *u = unalias (lv->type->elem);
  if (!param || u->kind != TK_STRUCT)
    return;
  resolve_struct (u);
  if (u->st && !u->st->is_heap)
    error_at (x->loc, "%qs cannot be assigned outside %<unsafe%> blocks as it "
	      "might refer to an object stored on stack; consider declaring "
	      "%qs as %<@[heap]%>", x->name.c_str (),
	      type_name (lv->type->elem).c_str ());
}

/* As with the official compiler, a mutable variable is not declared or
   assigned outside unsafe code a struct literal, RHS, of which a mutable
   field refers to an immutable variable.  */

static void
check_mut_field_refs (FnCtx &fc, Expr *rhs)
{
  rhs = strip_parens (rhs);
  /* Not in generic functions, as with the official compiler.  */
  if (!rhs || rhs->kind != E_STRUCT_INIT || fc.unsafe_depth > 0
      || fc.discard || translated_code (fc) || !fc.subst.empty ())
    return;
  VType *t = expr_type_quiet (fc, rhs);
  VType *u = t ? unalias (t) : nullptr;
  if (!u || u->kind != TK_STRUCT)
    return;
  resolve_struct (u);
  for (size_t i = 0; i < rhs->args.size (); i++)
    {
      const FieldInfo *fi = nullptr;
      if (i < rhs->names.size () && !rhs->positional)
	{
	  for (auto &f : u->st->fields)
	    if (f.name == rhs->names[i])
	      fi = &f;
	}
      else if (rhs->positional && i < u->st->fields.size ())
	fi = &u->st->fields[i];
      Expr *a = strip_parens (rhs->args[i]);
      if (!fi || !fi->is_mut || a->kind != E_PREFIX || a->op != T_AMP
	  || !a->a)
	continue;
      Expr *x = strip_parens (a->a);
      if (x->kind != E_IDENT)
	continue;
      LocalVar *lv = fc.lookup_var (x->name);
      if (lv ? !lv->is_mut && !lv->is_shared
	       && unalias (lv->type)->kind != TK_PTR
	  : fc.mod && !find_global (fc.mod, x->name)
	    && find_const (fc.mod, x->name))
	error_at (a->loc, "%qs is immutable, cannot have a mutable reference "
		  "to an immutable object", x->name.c_str ());
    }
}

/* As V's documentation has it, a mutable variable cannot be a reference
   to an immutable value, RHS.  */

static void
check_mut_ref_of_immutable (FnCtx &fc, Expr *rhs)
{
  /* The official compiler checks only `&x` of a variable, and not in
     parentheses.  */
  Upstream up = rhs && rhs->kind == E_PREFIX && rhs->a
		&& (strip_parens (rhs->a)->kind == E_SELECTOR
		    || (strip_parens (rhs->a)->kind == E_INDEX
			&& !array_header_cast_arg (rhs)))
		? Upstream::none : Upstream::error;
  while (rhs && rhs->kind == E_PAREN)
    {
      rhs = rhs->a;
      up = Upstream::none;
    }
  if (!rhs || rhs->kind != E_PREFIX || rhs->op != T_AMP || !rhs->a
      || fc.unsafe_depth > 0 || fc.discard || translated_code (fc))
    return;
  Expr *root = rhs->a;
  if (Expr *ha = array_header_cast_arg (rhs))
    root = ha;
  while (root && (root->kind == E_PAREN || root->kind == E_SELECTOR
		  || root->kind == E_INDEX))
    root = root->a;
  if (!root || root->kind != E_IDENT)
    return;
  LocalVar *lv = fc.lookup_var (root->name);
  if (lv && lv->is_shared ? !read_locked_part (fc, rhs->a).empty ()
      : lv && !lv->is_mut && (unalias (lv->type)->kind != TK_PTR
			      || root == strip_parens (rhs->a)))
    unsafe_rule (fc, rhs->loc, up, "%qs is immutable, cannot have a mutable "
		 "reference to it", root->name.c_str ());
}

/* As the official V compiler has it, refuse outside unsafe to copy into
   LHS a map from a variable, or an option or result of one that `?` or
   `!` unwraps, to copy an array into a variable that is assigned it from
   another, or into a mutable one that is declared from a field: the copy
   would share the arrays or maps of the original.  RHS, of the type RT,
   is the value of LHS, of the type LT, in the declaration or assignment
   S.  Generic functions may copy them, as with that compiler.  */

static void
check_collection_copy (FnCtx &fc, Stmt *s, size_t i, VType *rt, VType *lt)
{
  if (fc.unsafe_depth > 0 || fc.discard || !fc.subst.empty ()
      || !rt || is_error (rt)
      || i >= s->lhs.size () || i >= s->rhs.size ()
      || s->lhs.size () != s->rhs.size ())
    return;
  Expr *lhs = s->lhs[i], *rhs = s->rhs[i];
  if (lhs->kind == E_IDENT && lhs->name == "_")
    return;
  bool map = unalias (rt)->kind == TK_MAP;
  const char *map_copy = "cannot copy map: call %<move%> or %<clone%> method "
			 "(or use a reference)";
  if (s->kind == S_DECL)
    {
      if (map && rhs->kind == E_IDENT)
	error_at (rhs->loc, map_copy);
      else if (map && rhs->kind == E_OR && rhs->or_kind != OR_BLOCK && rhs->a
	       && rhs->a->kind != E_CALL
	       && !(rhs->or_kind == OR_PROPAGATE_RES
		    && rhs->a->kind == E_MAP_LIT))
	error_at (rhs->loc, map_copy);
      else if (i < s->lhs_mut.size () && s->lhs_mut[i]
	       && rt->kind == TK_ARRAY && rhs->kind == E_SELECTOR)
	{
	  Expr *root = rhs;
	  while (root->kind == E_SELECTOR || root->kind == E_PAREN)
	    root = root->a;
	  if (root->kind == E_IDENT && fc.lookup_var (root->name))
	    error_at (s->loc, "use %<mut array2 := array1.clone()%> instead of "
		      "%<mut array2 := array1%> (or use %<unsafe%>)");
	}
      return;
    }
  if (s->op != T_ASSIGN || rhs->kind != E_IDENT || lhs->kind != E_IDENT
      || !lt || is_error (lt))
    return;
  if (rt->kind == TK_ARRAY && lt->kind == TK_ARRAY
      && unalias (rt->elem) == unalias (lt->elem))
    error_at (s->loc, "use %<array2 = array1.clone()%> instead of "
	      "%<array2 = array1%> (or use %<unsafe%>)");
  else if (map && unalias (lt)->kind == TK_MAP)
    error_at (rhs->loc, map_copy);
}

/* V, the value of R, as a variable or a field that DEST_MUT tells to be
   mutable gets it: a slice of an array shares the memory of its parent,
   which, when either is mutable, V copies, with its nested arrays
   (outside unsafe), as the official compiler does.  */

Value
implicit_slice_clone (FnCtx &fc, Expr *r, Value v, bool dest_mut)
{
  if (!v.ok () || fc.unsafe_depth > 0 || r->kind != E_INDEX || !r->b
      || r->b->kind != E_RANGE || unalias (v.type)->kind != TK_ARRAY)
    return v;
  bool parent_mut = false;
  if (r->a->kind == E_IDENT)
    if (LocalVar *pv = fc.lookup_var (r->a->name))
      parent_mut = pv->is_mut;
  if (!dest_mut && !parent_mut)
    return v;
  return clone_array_deep (v, unalias (v.type)->elem, v.type);
}

/* Mark the threads in the values that S gives to `_', which nothing
   keeps.  */

static void
discard_unnamed (Stmt *s)
{
  if (s->lhs.size () == s->rhs.size ())
    for (size_t i = 0; i < s->lhs.size (); i++)
      if (s->lhs[i]->kind == E_IDENT && s->lhs[i]->name == "_")
	discard_threads (s->rhs[i]);
}

static void
lower_decl_stmt (FnCtx &fc, Stmt *s)
{
  discard_unnamed (s);
  /* Multi-value destructuring: a, b := f().  */
  if (s->lhs.size () > 1 && s->rhs.size () == 1)
    {
      Value v = lower_expr (fc, s->rhs[0]);
      if (!v.ok ())
	return;
      VType *tt = unalias (v.type);
      if (tt->kind != TK_TUPLE || tt->elems.size () != s->lhs.size ())
	{
	  error_at (s->loc, "assignment mismatch: %u variables but %qs "
			    "provides %u values",
		    (unsigned) s->lhs.size (), v.type->name.c_str (),
		    tt->kind == TK_TUPLE ? (unsigned) tt->elems.size () : 1u);
	  return;
	}
      tree tmp = fc.tmp (gcc_type (tt));
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, v.t));
      tree f = TYPE_FIELDS (gcc_type (tt));
      for (size_t i = 0; i < s->lhs.size (); i++, f = DECL_CHAIN (f))
	{
	  Expr *l = s->lhs[i];
	  if (l->kind != E_IDENT)
	    {
	      error_at (l->loc, "expected a variable name");
	      continue;
	    }
	  check_import_name (fc, fc.file, l->name, l->loc);
	  check_shadowing (fc, l->name, l->loc, ShadowKind::decl,
			   tt->elems[i]);
	  tree val = build3 (COMPONENT_REF, TREE_TYPE (f), tmp, f, NULL_TREE);
	  declare_local (fc, l->name, tt->elems[i], val, s->lhs_mut[i],
			 l->loc);
	}
      return;
    }
  if (s->lhs.size () != s->rhs.size ())
    {
      error_at (s->loc, "assignment mismatch: %u variables but %u values",
		(unsigned) s->lhs.size (), (unsigned) s->rhs.size ());
      return;
    }
  /* As with the official compiler, where code may read shared values
     without locking them, a shared variable itself is declared from only in
     a lock block, whatever it locks.  */
  if (flag_v_issue_compatible || fc.unsafe_depth > 0)
    {
      bool any_locked = false;
      for (auto &sc : fc.scopes)
	any_locked |= !sc.locked.empty ();
      for (Expr *r : s->rhs)
	if (!any_locked && !fc.discard && r->kind == E_IDENT
	    && refuse_unlocked_read (fc, r, "used as non-mut right-hand side "
				     "of assignment"))
	  return;
    }
  /* As with the official compiler, `shared x := place` of a shared field
     or element shares its block, and its lock.  */
  if (s->lhs.size () == 1 && s->lhs[0]->is_shared)
    {
      Expr *r = strip_parens (s->rhs[0]);
      tree blk;
      std::string bname;
      VType *sht = nullptr;
      if ((r->kind == E_SELECTOR || r->kind == E_INDEX)
	  && shared_block (fc, r, &blk, &bname, &sht) && sht
	  && unalias (sht)->kind == TK_SHARED)
	{
	  Expr *l = s->lhs[0];
	  check_import_name (fc, fc.file, l->name, l->loc);
	  check_shadowing (fc, l->name, l->loc, ShadowKind::decl,
			   unalias (sht)->elem);
	  tree p = fc.make_var (TREE_TYPE (blk), l->name.c_str ());
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (p), p, blk));
	  LocalVar *lv = fc.declare (l->name, unalias (sht)->elem, p, true,
				     l->loc);
	  lv->is_shared = true;
	  return;
	}
    }
  /* Evaluate all values first (a, b := b, a is not valid for new
     variables, but keep the order simple).  */
  std::vector<Value> vals;
  for (size_t i = 0; i < s->rhs.size (); i++)
    {
      /* As with the official compiler, a variable alone that only the
	 statements before narrow gives its declared type.  */
      std::string saved_uncast = fc.uncast_path;
      if (strip_parens (s->rhs[i])->kind == E_NIL && fc.unsafe_depth == 0
	  && !fc.discard && !translated_code (fc))
	unsafe_rule (fc, s->rhs[i]->loc, unless_generic (fc, Upstream::error),
		     "%<nil%> is only allowed in %<unsafe%> code");
      if (s->rhs[i]->kind == E_IDENT && fc.find_cast (s->rhs[i]->name))
	{
	  bool all = true;
	  for (auto &sc : fc.scopes)
	    for (auto &c : sc.casts)
	      if (c.path == s->rhs[i]->name && !c.fallthrough)
		all = false;
	  if (all)
	    fc.uncast_path = s->rhs[i]->name;
	}
      Expr *saved_tail = fc.ref_tail;
      fc.ref_tail = captured_heap_ref (fc, s->rhs[i]);
      Value v = lower_expr (fc, s->rhs[i]);
      fc.ref_tail = saved_tail;
      fc.uncast_path = saved_uncast;
      v = default_literal (v);
      if (v.ok () && v.type->kind == TK_VOID)
	{
	  error_at (s->rhs[i]->loc, "expression does not produce a value");
	  v = error_value ();
	}
      /* A variable initialized with nil is a voidptr, as with the
	 official V compiler.  */
      if (v.ok () && v.type->kind == TK_NIL)
	v = Value (null_pointer_node, bt.voidptr);
      if (v.ok () && v.type->kind == TK_NONE)
	{
	  error_at (s->rhs[i]->loc, "cannot infer the type of %qs; use a "
				    "cast such as %<?int(none)%>",
		    expr_to_string (s->rhs[i]).c_str ());
	  v = error_value ();
	}
      vals.push_back (v);
    }
  for (size_t i = 0; i < vals.size (); i++)
    vals[i] = implicit_slice_clone (fc, s->rhs[i], vals[i], s->lhs_mut[i]);
  if (s->lhs.size () > 1)
    for (auto &v : vals)
      if (v.ok () && !TREE_CONSTANT (v.t))
	v.t = save_to_tmp (fc, v.t);
  for (size_t i = 0; i < s->lhs.size (); i++)
    {
      Expr *l = s->lhs[i];
      Value v = vals[i];
      if (l->kind != E_IDENT)
	{
	  error_at (l->loc, "expected a variable name on the left of %<:=%>");
	  continue;
	}
      if (!v.ok ())
	{
	  /* Declare a poisoned variable to avoid cascading errors.  */
	  LocalVar *lv = fc.declare (l->name, bt.err, error_mark_node, true,
				     l->loc);
	  (void) lv;
	  continue;
	}
      check_import_name (fc, fc.file, l->name, l->loc);
      check_shadowing (fc, l->name, l->loc, ShadowKind::decl, v.type);
      /* As with the official compiler, not those that take the values of one
	 call.  */
      if (!fc.discard)
	check_declared_name (fc.file, l->name, "variable name", l->loc, false);
      if (l->is_shared || (s->lhs_mut[i] && false))
	{
	  /* shared x := value: allocate the shared block.  As with the
	     official compiler, a reference to a struct, an array or a map
	     shares a copy of what it refers to.  */
	  VType *vu = unalias (v.type);
	  /* A shared value, as a function returning one gives, is shared,
	     with its lock.  */
	  if (vu->kind == TK_SHARED && vu->elem)
	    {
	      tree p = fc.make_var (TREE_TYPE (v.t), l->name.c_str ());
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (p), p, v.t));
	      LocalVar *lv = fc.declare (l->name, vu->elem, p, true, l->loc);
	      lv->is_shared = true;
	      continue;
	    }
	  bool from_ref = false;
	  if (vu->kind == TK_PTR)
	    {
	      VType *eu = unalias (vu->elem);
	      if (eu->kind == TK_STRUCT || eu->kind == TK_ARRAY
		  || eu->kind == TK_MAP)
		{
		  v = Value (build_simple_mem_ref (save_to_tmp (fc, v.t)),
			     vu->elem);
		  from_ref = true;
		}
	    }
	  VType *sh = shared_of (v.type);
	  tree pt = gcc_type (sh);
	  tree blk_t = TREE_TYPE (pt);
	  tree p = fc.make_var (pt, l->name.c_str ());
	  fc.add (build2 (MODIFY_EXPR, pt, p,
			  fold_convert (pt, build_alloc (TYPE_SIZE_UNIT
							 (blk_t)))));
	  tree mf = TYPE_FIELDS (blk_t);
	  tree vf = DECL_CHAIN (mf);
	  tree blk = build_simple_mem_ref (p);
	  fc.add (build2 (MODIFY_EXPR, ptr_type_node,
			  build3 (COMPONENT_REF, ptr_type_node, blk, mf,
				  NULL_TREE),
			  build_call_n (rt ("__v_mutex_new"), 0)));
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (vf),
			  build3 (COMPONENT_REF, TREE_TYPE (vf), blk, vf,
				  NULL_TREE), v.t));
	  LocalVar *lv = fc.declare (l->name, v.type, p, true, l->loc);
	  lv->is_shared = true;
	  lv->shared_ref = from_ref;
	  continue;
	}
      if (s->is_static)
	{
	  /* mut static x := value: a function-local static, in unsafe code
	     and functions alone, as with the official compiler.  */
	  if (fc.unsafe_depth == 0
	      && !(fc.file && fc.file->is_translated)
	      && !(fc.fn && fc.fn->decl
		   && find_attr (fc.fn->decl->attrs, "unsafe")))
	    error_at (l->loc, "static variables are supported only in "
		      "translated code, %<unsafe{}%> blocks, or in "
		      "%<@[unsafe] fn%>");
	  tree gt = gcc_type (v.type);
	  tree var = build_decl (l->loc, VAR_DECL,
				 get_identifier (symbol_part (l->name)
						 .c_str ()), gt);
	  TREE_STATIC (var) = 1;
	  DECL_CONTEXT (var) = fc.fndecl;
	  TREE_USED (var) = 1;
	  if (TREE_CONSTANT (v.t))
	    DECL_INITIAL (var) = v.t;
	  else
	    {
	      /* Initialize once at first use.  */
	      tree flag = build_decl (l->loc, VAR_DECL,
				      get_identifier ((symbol_part (l->name)
						       + "_initialized")
						      .c_str ()),
				      boolean_type_node);
	      TREE_STATIC (flag) = 1;
	      DECL_CONTEXT (flag) = fc.fndecl;
	      DECL_ARTIFICIAL (flag) = 1;
	      fc.vars.push_back (flag);
	      tree init = alloc_stmt_list ();
	      append_to_statement_list_force
		(build2 (MODIFY_EXPR, gt, var, v.t), &init);
	      append_to_statement_list_force
		(build2 (MODIFY_EXPR, boolean_type_node, flag,
			 boolean_true_node), &init);
	      fc.add (build3 (COND_EXPR, void_type_node,
			      build1 (TRUTH_NOT_EXPR, boolean_type_node, flag),
			      init, build_empty_stmt (l->loc)));
	    }
	  fc.vars.push_back (var);
	  fc.declare (l->name, v.type, var, true, l->loc);
	  continue;
	}
      check_collection_copy (fc, s, i, v.type, nullptr);
      if (i < s->rhs.size ())
	{
	  check_ref_of_const (fc, s->rhs[i]);
	  check_ref_param_given (fc, s->rhs[i]);
	}
      LocalVar *dl = declare_local (fc, l->name, v.type, v.t,
				    s->lhs_mut[i], l->loc);
      if (dl && s->lhs_mut[i] && i < s->rhs.size ())
	{
	  dl->aliases_immutable = aliases_immutable_p (fc, s->rhs[i], v.type);
	  dl->refs_immutable = unalias (v.type)->kind == TK_PTR
			       ? refs_immutable_p (fc, s->rhs[i]) : 0;
	  check_mut_ref_of_immutable (fc, s->rhs[i]);
	  check_mut_field_refs (fc, s->rhs[i]);
	}
      if (s->is_volatile && dl)
	{
	  if (dl->is_ref)
	    /* Heap storage: what the pointer to it points to.  */
	    DECL_LANG_FLAG_0 (dl->decl) = 1;
	  else
	    mark_volatile_decl (dl->decl, v.type);
	}
      if (l->is_atomic && dl)
	{
	  if (atomic_type_ok (v.type))
	    {
	      dl->is_atomic = true;
	      mark_atomic_decl (dl->decl, dl->is_ref);
	    }
	  else
	    stricter_rule (l->loc, Upstream::none,
			   "an atomic value is a number, a %<bool%>, an "
			   "%<enum%>, a pointer or a function of at most 8 "
			   "bytes");
	}
      if (!s->lhs_mut[i] && s->lhs.size () == 1)
	if (LocalVar *lv = fc.lookup_var (l->name))
	  lv->init_expr = s->rhs[i];
      /* Also one made in an unsafe block, which may be mutable.  */
      const Expr *of = s->rhs.size () == s->lhs.size ()
		       ? strip_parens (s->rhs[i]) : nullptr;
      if (of && of->kind == E_UNSAFE && of->block
	  && of->block->stmts.size () == 1
	  && of->block->stmts[0]->kind == S_EXPR
	  && of->block->stmts[0]->expr)
	of = strip_parens (of->block->stmts[0]->expr);
      if (of && of->kind == E_IDENT)
	if (LocalVar *src = fc.lookup_var (of->name))
	  if (src->elem_ref == 1)
	    if (LocalVar *lv = fc.lookup_var (l->name))
	      lv->elem_ref = 2;
    }
}

static TokKind
compound_op (TokKind k)
{
  switch (k)
    {
    case T_PLUS_ASSIGN: return T_PLUS;
    case T_MINUS_ASSIGN: return T_MINUS;
    case T_STAR_ASSIGN: return T_STAR;
    case T_SLASH_ASSIGN: return T_SLASH;
    case T_PERCENT_ASSIGN: return T_PERCENT;
    case T_POW_ASSIGN: return T_POW;
    case T_AMP_ASSIGN: return T_AMP;
    case T_PIPE_ASSIGN: return T_PIPE;
    case T_CARET_ASSIGN: return T_CARET;
    case T_SHL_ASSIGN: return T_SHL;
    case T_SHR_ASSIGN: return T_SHR;
    case T_USHR_ASSIGN: return T_USHR;
    case T_AND_ASSIGN: return T_AND;
    case T_OR_ASSIGN: return T_OR;
    default: return T_EOF;
    }
}

static void lower_assign_stmt_1 (FnCtx &fc, Stmt *s);

/* A struct declared in a function, which only the function names.  As
   with the official compiler, it prints as Name@local@function.  */

static void
lower_local_struct (FnCtx &fc, Stmt *s)
{
  StructDecl *sd = s->sdecl;
  if (!sd)
    return;
  if (!sd->generic_params.empty ())
    {
      error_at (sd->loc, "a struct of a function cannot be generic");
      return;
    }
  if (fc.local_types.count (sd->name))
    {
      error_at (sd->loc, "redefinition of type %qs", sd->name.c_str ());
      return;
    }
  sd->mod = fc.mod;
  sd->file = fc.file;
  std::string where = "anon";
  if (fc.fn)
    {
      where = fc.fn->name;
      if (fc.fn->recv)
	where = fc.fn->recv->name.substr (fc.fn->recv->name.rfind ('.') + 1)
		+ "_x2e_" + where;
    }
  VType *t = new VType ();
  t->kind = TK_STRUCT;
  t->decl = sd;
  t->mod = fc.mod;
  t->name = sd->name + "@local@" + where;
  /* The same in each module that has an instance of a generic function.  */
  expanded_location x = expand_location (sd->loc);
  t->ident = sd->name + "@" + where + "@" + (x.file ? lbasename (x.file) : "")
	     + ":" + std::to_string (x.line) + ":" + std::to_string (x.column);
  for (auto &p : fc.subst)
    t->ident += "," + p.first + "=" + type_identity (p.second);
  t->cname = (fc.mod && !fc.mod->cprefix.empty () ? fc.mod->cprefix + "__"
	      : std::string ()) + sd->name + "__local";
  t->st = new StructInfo ();
  t->st->is_union = sd->is_union;
  fc.local_types[sd->name] = t;
  t->st->locals = fc.local_types;
}

static void
lower_assign_stmt (FnCtx &fc, Stmt *s)
{
  discard_unnamed (s);
  /* C.errno, which is a macro in C, unless the program declares it.  */
  if (s->kind == S_ASSIGN && s->op == T_ASSIGN && s->lhs.size () == 1
      && s->rhs.size () == 1 && !comp.c_globals.count ("errno"))
    {
      Expr *l = strip_parens (s->lhs[0]);
      if (l->kind == E_SELECTOR && l->name == "errno" && l->a
	  && l->a->kind == E_IDENT && l->a->name == "C"
	  && !fc.lookup_var ("C"))
	{
	  Value v = lower_expr (fc, s->rhs[0], bt.int_);
	  v = convert_to (fc, v, bt.int_, s->rhs[0]->loc, "assignment");
	  if (v.ok ())
	    fc.add (build_call_n (rt ("__v_set_errno"), 1, v.t));
	  return;
	}
    }
  /* As with the official compiler, a narrowed place given a value of
     another type than the one it is narrowed to is no longer narrowed;
     one given a value of that type stays narrowed.  */
  std::vector<Expr *> ends;
  if (s->kind == S_ASSIGN && s->op == T_ASSIGN
      && s->lhs.size () == s->rhs.size ())
    for (size_t i = 0; i < s->lhs.size (); i++)
      {
	std::string path;
	Expr *l = strip_parens (s->lhs[i]);
	const SmartCast *c = l && expr_path (l, path) ? fc.find_cast (path)
			     : nullptr;
	if (!c || !c->to)
	  continue;
	VType *rt_ = expr_type_quiet (fc, s->rhs[i]);
	if (rt_ && rt_->kind == TK_INT_LIT)
	  rt_ = bt.int_;
	else if (rt_ && rt_->kind == TK_FLOAT_LIT)
	  rt_ = bt.f64;
	/* As with the official compiler, a call that is given the place
	   itself as a `mut` argument and gives the declared sum type keeps
	   it narrowed too (`s = update(mut s)`): what the place then holds
	   is checked where it is read.  */
	Expr *rx = strip_parens (s->rhs[i]);
	bool mut_self = false;
	if (rt_ && rx->kind == E_CALL && c->from
	    && unalias (c->from)->kind == TK_SUM
	    && unalias (rt_) == unalias (c->from))
	  for (Expr *a : rx->args)
	    {
	      std::string ap;
	      if (a && a->is_mut && expr_path (strip_parens (a), ap)
		  && ap == path)
		mut_self = true;
	    }
	if (!rt_ || (unalias (rt_) != unalias (c->to) && !mut_self))
	  ends.push_back (l);
      }
  lower_assign_stmt_1 (fc, s);
  if (s->kind == S_ASSIGN && s->op == T_ASSIGN
      && s->lhs.size () == s->rhs.size ())
    for (size_t i = 0; i < s->lhs.size (); i++)
      {
	Expr *l = strip_parens (s->lhs[i]);
	if (l->kind == E_IDENT && l->name != "_")
	  {
	    check_ref_of_const (fc, s->rhs[i]);
	    check_mut_field_refs (fc, s->rhs[i]);
	  }
      }
  for (Expr *l : ends)
    end_casts_here (fc, l, true);
  /* What the targets held is replaced, and with it the narrowings of
     their parts, as with the official compiler.  */
  for (Expr *l : s->lhs)
    end_casts_here (fc, l, false);
  /* As with the official compiler, an option that is none where it is
     given a value of its payload type holds that payload afterwards.  */
  if (s->kind == S_ASSIGN && s->op == T_ASSIGN && !fc.none_places.empty ()
      && s->lhs.size () == s->rhs.size ())
    for (size_t i = 0; i < s->lhs.size (); i++)
      {
	std::string path;
	Expr *l = strip_parens (s->lhs[i]);
	if (!l || !expr_path (l, path)
	    || std::find (fc.none_places.begin (), fc.none_places.end (),
			  path) == fc.none_places.end ()
	    || fc.find_cast (path))
	  continue;
	VType *lt = expr_static_type (fc, l);
	VType *rt = expr_type_quiet (fc, s->rhs[i]);
	if (!lt || !rt || unalias (lt)->kind != TK_OPTION)
	  continue;
	/* Literals as the types they default to, and no variant of a sum,
	   as with the official compiler.  */
	if (rt->kind == TK_INT_LIT)
	  rt = bt.int_;
	else if (rt->kind == TK_FLOAT_LIT)
	  rt = bt.f64;
	VType *elem = unalias (lt)->elem;
	if (unalias (rt) == unalias (elem) && unalias (elem)->kind != TK_VOID)
	  {
	    fc.fallthrough_casts = true;
	    push_cast (fc, l, lt, elem, -1);
	    fc.fallthrough_casts = false;
	  }
      }
}

/* Whether evaluating E may change the state of the program: whether it
   calls, receives, increments...  */

bool
may_change_state (Expr *e)
{
  if (!e)
    return false;
  switch (e->kind)
    {
    case E_CALL: case E_POSTFIX: case E_SPAWN: case E_SELECT: case E_LOCK:
    case E_OR: case E_IF: case E_MATCH: case E_COMPTIME_CALL: case E_DUMP:
      return true;
    case E_UNSAFE:
      /* `unsafe { x }` as x.  */
      if (e->block && e->block->stmts.size () == 1
	  && e->block->stmts[0]->kind == S_EXPR)
	return may_change_state (e->block->stmts[0]->expr);
      return true;
    case E_PREFIX:
      if (e->op == T_ARROW)
	return true;
      break;
    case E_FN_LIT: case E_TYPEOF: case E_SIZEOF: case E_OFFSETOF:
    case E_ISREFTYPE:
      return false;
    default:
      break;
    }
  if (may_change_state (e->a) || may_change_state (e->b)
      || may_change_state (e->c))
    return true;
  for (Expr *x : e->args)
    if (may_change_state (x))
      return true;
  return false;
}

/* Whether the place L that an assignment changes is resolved after its
   value is evaluated, as with the official compiler, which the value can
   change, growing the array or replacing a map value: an element of an
   array, or a place in a map.  The field of an element of an array is
   resolved first.  */

bool
late_target_p (FnCtx &fc, Expr *l)
{
  Expr *x = strip_parens (l);
  bool outer = true;
  while (x && (x->kind == E_SELECTOR || x->kind == E_INDEX))
    {
      if (x->kind == E_INDEX && x->b && x->b->kind != E_RANGE && !x->flag)
	{
	  VType *t = expr_type_quiet (fc, x->a);
	  VType *u = t && !is_error (t) ? unalias (t) : nullptr;
	  while (u && u->kind == TK_PTR)
	    u = unalias (u->elem);
	  if (u && (u->kind == TK_MAP || (outer && u->kind == TK_ARRAY)))
	    return true;
	}
      outer = false;
      x = strip_parens (x->a);
    }
  return false;
}

/* Whether the place L is in the value that a smart cast or `as' takes out of
   a sum or an option, which the value assigned to L may replace: in safe
   code it is then looked up after that.  */

static bool
in_narrowed_p (FnCtx &fc, Expr *l)
{
  if (flag_v_issue_compatible || fc.unsafe_depth > 0)
    return false;
  for (Expr *x = strip_parens (l); x; x = strip_parens (x->a))
    {
      std::string path;
      if (x->kind == E_AS || (expr_path (x, path) && fc.find_cast (path)))
	return true;
      if (x->kind != E_SELECTOR && x->kind != E_INDEX)
	break;
      /* Also a field that all variants of a sum have.  */
      VType *of = x->kind == E_SELECTOR ? expr_type_quiet (fc, x->a) : nullptr;
      of = of && !is_error (of) ? unalias (of) : nullptr;
      while (of && of->kind == TK_PTR)
	of = unalias (of->elem);
      if (of && of->kind == TK_SUM)
	return true;
    }
  return false;
}

/* Whether the assignment of VALUE to the place L resolves L after its
   operands, which can change where it is: VALUE or an index of L may
   change the state of the program.  */

bool
late_place_p (FnCtx &fc, Expr *l, Expr *value)
{
  bool changes = may_change_state (value);
  for (Expr *x = strip_parens (l);
       !changes && x && (x->kind == E_SELECTOR || x->kind == E_INDEX);
       x = strip_parens (x->a))
    if (x->kind == E_INDEX && may_change_state (x->b))
      changes = true;
  return changes && (late_target_p (fc, l) || in_narrowed_p (fc, l));
}

/* A copy of the place L whose index operands are evaluated now, before
   the value that is assigned to it, into variables of the scope.  */

Expr *
pre_evaluate_indexes (FnCtx &fc, Expr *l)
{
  Expr *x = strip_parens (l);
  if (!x || (x->kind != E_SELECTOR && x->kind != E_INDEX))
    return l;
  Expr *c = new Expr (*x);
  c->a = pre_evaluate_indexes (fc, x->a);
  if (x->kind == E_INDEX && x->b && x->b->kind != E_RANGE
      && x->b->kind != E_INT && x->b->kind != E_STRING)
    {
      VType *t = expr_type_quiet (fc, c->a);
      VType *u = t && !is_error (t) ? unalias (t) : nullptr;
      while (u && u->kind == TK_PTR)
	u = unalias (u->elem);
      VType *kt = u && u->kind == TK_MAP ? u->elem : nullptr;
      Value k = lower_expr (fc, x->b, kt ? kt : bt.int_);
      if (k.ok () && k.t)
	{
	  if (kt)
	    k = map_key_value (fc, k, kt, x->b->loc);
	  else
	    k = default_literal (k);
	  if (!k.ok ())
	    return c;
	  static unsigned counter;
	  std::string name = "\x01index" + std::to_string (counter++);
	  tree tmp = fc.tmp (TREE_TYPE (k.t));
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, k.t));
	  fc.declare (name, k.type, tmp, false, x->b->loc)->implicit = true;
	  Expr *id = new Expr ();
	  id->kind = E_IDENT;
	  id->name = name;
	  id->loc = x->b->loc;
	  c->b = id;
	}
    }
  return c;
}

/* Whether OP=, with VALUE, of the place L combines a value that
   `a.first ()` or `a.last ()` of an array is, or holds, with an operator
   that its type overloads, where VALUE may change the array.  */

static bool
picks_element_p (FnCtx &fc, Expr *l, TokKind op, Expr *value)
{
  Expr *x = strip_parens (l);
  while (x && (x->kind == E_SELECTOR || x->kind == E_INDEX))
    x = strip_parens (x->a);
  if (!x || !first_last_call (x) || !may_change_state (value))
    return false;
  VType *at = expr_type_quiet (fc, x->a->a), *lt = expr_static_type (fc, l);
  if (!at || unalias (at)->kind != TK_ARRAY || !lt)
    return false;
  VType *u = unalias (lt);
  return (u->kind == TK_STRUCT || u->kind == TK_SUM)
	 && find_method (lt, tok_kind_name (op), nullptr);
}

/* L, where picks_element_p holds, with the element that `a.last ()` is now
   by its index, as the official compiler has it: the value may append
   others.  */

static Expr *
pick_element (FnCtx &fc, Expr *l)
{
  Expr *x = strip_parens (l);
  Expr *c = new Expr (*x);
  if (!first_last_call (x))
    {
      c->a = pick_element (fc, x->a);
      return c;
    }
  /* An empty array panics.  */
  Value v = lower_lvalue (fc, x);
  if (!v.ok ())
    return l;
  save_to_tmp (fc, addr_of (fc, v));
  Expr *a = pre_evaluate_indexes (fc, x->a->a);
  Value arr = lower_expr (fc, a);
  if (!arr.ok ())
    return l;
  tree it = gcc_type (bt.int_), tmp = fc.tmp (it);
  fc.add (build2 (MODIFY_EXPR, it, tmp,
		  x->a->name == "first" ? build_zero_cst (it)
		  : build2 (MINUS_EXPR, it,
			    fold_convert (it, arr_field (arr.t, "len")),
			    build_one_cst (it))));
  static unsigned counter;
  std::string name = "\x01pick" + std::to_string (counter++);
  fc.declare (name, bt.int_, tmp, false, x->loc)->implicit = true;
  Expr *id = new Expr ();
  id->kind = E_IDENT;
  id->name = name;
  id->loc = x->loc;
  c->kind = E_INDEX;
  c->name.clear ();
  c->a = a;
  c->b = id;
  return c;
}

/* V, copied to a variable unless constant or a place.  */

Value
value_to_tmp (FnCtx &fc, Value v)
{
  /* A place is read where it is used.  */
  if (v.ok () && v.t && !TREE_CONSTANT (v.t) && !v.lvalue)
    {
      tree t = fc.tmp (TREE_TYPE (v.t));
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (t), t, v.t));
      v.t = t;
      v.lvalue = false;
    }
  return v;
}

static void lower_compound_assign (FnCtx &fc, Stmt *s, Expr *le,
				   Value *pre,
				   Value *left = nullptr);

static void
lower_assign_stmt_1 (FnCtx &fc, Stmt *s)
{
  for (Expr *l : s->lhs)
    {
      check_alias_write (fc, l, false);
      Expr *x = l;
      while (x->kind == E_PAREN && x->a)
	x = x->a;
      /* As the official V compiler has it.  */
      if (x->kind == E_PREFIX && x->op == T_STAR && fc.unsafe_depth == 0
	  && !fc.discard && !translated_code (fc))
	unsafe_rule (fc, s->loc, unless_generic (fc, Upstream::error),
		     "modifying variables via dereferencing can only be done "
		     "in %<unsafe%> blocks");
    }
  /* A variable that is assigned an immutable value shares its arrays and
     maps from then on.  */
  if (s->op == T_ASSIGN && s->lhs.size () == s->rhs.size ())
    for (size_t i = 0; i < s->lhs.size (); i++)
      if (s->lhs[i]->kind == E_IDENT)
	if (LocalVar *lv = fc.lookup_var (s->lhs[i]->name))
	  {
	    if (s->rhs[i]->kind == E_IDENT)
	      check_collection_copy (fc, s, i,
				     expr_static_type (fc, s->rhs[i]),
				     lv->type);
	    if (lv->is_mut && s->op == T_ASSIGN)
	      check_mut_ref_of_immutable (fc, s->rhs[i]);
	    /* The official compiler does not follow what a `mut` parameter
	       is assigned.  */
	    if (lv->is_mut && !(flag_v_issue_compatible && lv->is_mut_param)
		&& aliases_immutable_p (fc, s->rhs[i], lv->type))
	      lv->aliases_immutable = true;
	  }
  /* What replaces fields, or clones of maps that do.  */
  for (size_t i = 0; i < s->lhs.size (); i++)
    note_field_replaced (fc, s->lhs[i],
			 s->op == T_ASSIGN && s->lhs.size () == s->rhs.size ()
			 ? s->rhs[i] : nullptr);
  if (s->op == T_ASSIGN)
    {
      if (s->lhs.size () > 1 && s->rhs.size () == 1)
	{
	  /* a, b = f() */
	  Value v = lower_expr (fc, s->rhs[0]);
	  if (!v.ok ())
	    return;
	  VType *tt = unalias (v.type);
	  if (tt->kind != TK_TUPLE || tt->elems.size () != s->lhs.size ())
	    {
	      error_at (s->loc, "assignment mismatch");
	      return;
	    }
	  tree tmp = fc.tmp (gcc_type (tt));
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, v.t));
	  tree f = TYPE_FIELDS (gcc_type (tt));
	  for (size_t i = 0; i < s->lhs.size (); i++, f = DECL_CHAIN (f))
	    {
	      if (s->lhs[i]->kind == E_IDENT && s->lhs[i]->name == "_")
		continue;
	      Value ev (build3 (COMPONENT_REF, TREE_TYPE (f), tmp, f,
				NULL_TREE), tt->elems[i]);
	      Value r = lower_assign_value (fc, s->lhs[i], ev, s->loc);
	      if (r.t)
		fc.add (r.t);
	    }
	  return;
	}
      if (s->lhs.size () != s->rhs.size ())
	{
	  error_at (s->loc, "assignment mismatch: %u variables but %u values",
		    (unsigned) s->lhs.size (), (unsigned) s->rhs.size ());
	  return;
	}
      if (s->lhs.size () == 1)
	{
	  if (s->lhs[0]->kind == E_IDENT && s->lhs[0]->name == "_")
	    {
	      Value v = lower_expr (fc, s->rhs[0]);
	      if (v.ok () && v.type->kind == TK_VOID && !v.noreturn)
		error_at (s->rhs[0]->loc, "expression does not produce a "
			  "value");
	      if (v.ok ())
		fc.add (v.t);
	      return;
	    }
	  /* An element of an array or a place in a map is resolved after
	     the value, which can change it, as with the official compiler,
	     but for its indexes.  */
	  Expr *target = s->lhs[0];
	  bool late = late_place_p (fc, target, s->rhs[0]);
	  if (late)
	    {
	      fc.push_scope ();
	      target = pre_evaluate_indexes (fc, target);
	    }
	  VType *lt = expr_static_type (fc, target);
	  /* Branches that give another type than the one that the target is
	     narrowed to give its declared one, which ends the narrowing, as
	     with the official compiler.  */
	  Expr *given = strip_parens (s->rhs[0]);
	  std::string narrowed;
	  if (lt && (given->kind == E_IF || given->kind == E_MATCH)
	      && expr_path (strip_parens (target), narrowed)
	      && fc.find_cast (narrowed))
	    {
	      VType *t = expr_type_quiet (fc, given);
	      if (t && !is_error (t) && unalias (t) != unalias (lt))
		{
		  std::string saved = fc.uncast_path;
		  fc.uncast_path = narrowed;
		  LocalVar *lv = fc.lookup_var (narrowed);
		  lt = lv ? lv->type : expr_static_type (fc, target);
		  fc.uncast_path = saved;
		}
	    }
	  /* A closure assigned to a variable that it captures, `f = fn [f]
	     ...`, captures itself, as with the official compiler.  */
	  std::string saved_self = fc.self_capture;
	  fc.self_capture = target->kind == E_IDENT
			    && strip_parens (s->rhs[0])->kind == E_FN_LIT
			    ? target->name : std::string ();
	  Value v = lower_expr (fc, s->rhs[0], lt);
	  fc.self_capture = saved_self;
	  if (v.ok ())
	    {
	      if (late)
		v = value_to_tmp (fc, v);
	      Value r = lower_assign_value (fc, target, v, s->loc);
	      if (r.t)
		fc.add (r.t);
	    }
	  if (late)
	    fc.pop_scope ();
	  return;
	}
      /* Parallel assignment: evaluate everything first.  */
      std::vector<Value> vals;
      for (size_t i = 0; i < s->rhs.size (); i++)
	{
	  VType *lt = expr_static_type (fc, s->lhs[i]);
	  Value v = lower_expr (fc, s->rhs[i], lt);
	  if (v.ok () && v.t && !TREE_CONSTANT (v.t))
	    {
	      /* Always copy: a, b = b, a needs the old values.  */
	      tree t = fc.tmp (TREE_TYPE (v.t));
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (t), t, v.t));
	      v.t = t;
	      v.lvalue = false;
	    }
	  vals.push_back (v);
	}
      for (size_t i = 0; i < s->lhs.size (); i++)
	{
	  if (!vals[i].ok ())
	    continue;
	  if (s->lhs[i]->kind == E_IDENT && s->lhs[i]->name == "_")
	    continue;
	  Value r = lower_assign_value (fc, s->lhs[i], vals[i], s->loc);
	  if (r.t)
	    fc.add (r.t);
	}
      return;
    }
  /* Compound assignment.  */
  if (s->lhs.size () != 1 || s->rhs.size () != 1)
    {
      error_at (s->loc, "compound assignment needs one target and one value");
      return;
    }
  /* As for `=`, an element of an array or a place in a map is resolved
     after the value.  */
  Expr *le = s->lhs[0];
  bool pick = picks_element_p (fc, le, compound_op (s->op), s->rhs[0]);
  if (pick || late_place_p (fc, le, s->rhs[0]))
    {
      fc.push_scope ();
      le = pick ? pick_element (fc, le) : pre_evaluate_indexes (fc, le);
      VType *lt = expr_static_type (fc, le);
      /* The operator of a struct or a sum, which it overloads, takes the
	 value that the place has before the value given it is evaluated,
	 as with the official compiler.  */
      Value left;
      if (lt && (unalias (lt)->kind == TK_STRUCT
		 || unalias (lt)->kind == TK_SUM))
	{
	  left = lower_expr (fc, le);
	  if (left.ok ())
	    {
	      tree tmp = fc.tmp (TREE_TYPE (left.t));
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, left.t));
	      left = Value (tmp, left.type);
	    }
	}
      Value pre = lower_expr (fc, s->rhs[0], lt);
      if (pre.ok ())
	{
	  pre = value_to_tmp (fc, pre);
	  lower_compound_assign (fc, s, le, &pre,
				 left.ok () ? &left : nullptr);
	}
      fc.pop_scope ();
      return;
    }
  lower_compound_assign (fc, s, le, nullptr);
}

/* Lower the compound assignment S to the place LE, of the value PRE that
   is evaluated already if not null.  */

static void
lower_compound_assign (FnCtx &fc, Stmt *s, Expr *le, Value *pre,
		       Value *left)
{
  TokKind op = compound_op (s->op);
  /* `l[i] op= v` of a type that overloads `[]` and `[]=`: read through the
     one, and write through the other, the index evaluated once, as with
     the official compiler.  */
  if (le->kind == E_INDEX && !le->flag && !pre && !left)
    if (VType *bt0 = expr_type_quiet (fc, le->a))
      {
	FnInfo *get = find_method (bt0, "[]", nullptr);
	FnInfo *set = find_method (bt0, "[]=", nullptr);
	VType *ub = unalias (bt0);
	if (get && set && (ub->kind == TK_STRUCT || bt0->kind == TK_ALIAS))
	  {
	    Value base = lower_lvalue (fc, le->a);
	    if (!base.ok ())
	      return;
	    if (base.lvalue)
	      {
		bool m = base.is_mut;
		tree p = save_to_tmp (fc, addr_of (fc, base));
		base = Value (build_simple_mem_ref (p), base.type);
		base.lvalue = true;
		base.is_mut = m;
	      }
	    resolve_fn (get);
	    Value idx;
	    if (!slice_index_arg (fc, get, le, idx))
	      idx = lower_expr (fc, le->b, get->params.empty () ? nullptr
					      : get->params[0]);
	    if (!idx.ok ())
	      return;
	    idx = Value (save_to_tmp (fc, idx.t), idx.type);
	    std::vector<Value> gargs;
	    gargs.push_back (idx);
	    Value cur = call_method_value (fc, get, base, gargs, s->loc);
	    if (!cur.ok ())
	      return;
	    Value rhs = lower_expr (fc, s->rhs[0], cur.type);
	    if (!rhs.ok ())
	      return;
	    Value res = build_binop (fc, op, cur, rhs, s->loc);
	    if (!res.ok ())
	      return;
	    res = convert_to (fc, res, cur.type, s->loc);
	    if (!res.ok ())
	      return;
	    std::vector<Value> sargs;
	    sargs.push_back (idx);
	    sargs.push_back (res);
	    Value done = call_method_value (fc, set, base, sargs, s->loc);
	    if (done.ok () && done.t)
	      fc.add (done.t);
	    return;
	  }
      }
  /* Map element: m[k] op= v.  */
  Value lv = auto_deref_target (fc, le, lower_lvalue (fc, le), nullptr);
  if (!lv.ok ())
    return;
  if ((op == T_PLUS || op == T_MINUS) && mut_ref_number_param (fc, le))
    lv = deref (lv);
  if (!writable_ok (fc, lv, le, s->loc, s->op))
    return;
  bool atomic = atomic_ref_p (lv.t);
  tree addr = save_to_tmp (fc, build_fold_addr_expr (lv.t));
  Value cur (build_simple_mem_ref (addr), lv.type);
  cur.lvalue = true;
  /* The value that a struct or a sum, of an operator it overloads, has
     before a value that may change it is evaluated, as with the official
     compiler.  */
  Value before;
  if (!pre && !left && may_change_state (s->rhs[0])
      && (unalias (lv.type)->kind == TK_STRUCT
	  || unalias (lv.type)->kind == TK_SUM)
      && find_method (lv.type, tok_kind_name (op), nullptr))
    {
      tree tmp = fc.tmp (TREE_TYPE (cur.t));
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, cur.t));
      before = Value (tmp, lv.type);
      left = &before;
    }
  Value rhs = pre ? *pre : lower_expr (fc, s->rhs[0], lv.type);
  if (!rhs.ok ())
    return;
  /* A literal count of the width of the place or more, which `x << 40` is
     refused for, gives 0 here, as with the official compiler.  */
  if ((op == T_SHL || op == T_SHR || op == T_USHR)
      && rhs.type->kind == TK_INT_LIT)
    rhs = default_literal (rhs);
  if (atomic)
    {
      atomic_update (fc, addr, lv.type, op, rhs, s->loc);
      return;
    }
  if (refuse_int_as_float (fc, rhs, lv.type, s->loc, nullptr))
    return;
  Value res = build_binop (fc, op, left ? *left : cur, rhs, s->loc);
  if (!res.ok ())
    return;
  /* x >>>= n keeps the type of x, which in a translated file the value
     converts to as C has it.  */
  if (op == T_USHR && !translated_code (fc))
    res = Value (fold_convert (gcc_type (lv.type), res.t), lv.type);
  res = convert_to (fc, res, lv.type, s->loc);
  if (!res.ok ())
    return;
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (cur.t), cur.t, res.t));
}

static void
lower_for_c (FnCtx &fc, Stmt *s)
{
  fc.push_scope ();
  if (s->init)
    {
      /* The variables of a C for loop are mutable.  */
      if (s->init->kind == S_DECL)
	for (size_t i = 0; i < s->init->lhs_mut.size (); i++)
	  s->init->lhs_mut[i] = true;
      lower_stmt (fc, s->init);
    }
  tree top = local_label (fc);
  tree brk = local_label (fc);
  tree cont = local_label (fc);
  fc.add (label_stmt (top));
  if (s->expr)
    {
      Value c = lower_expr (fc, s->expr, bt.bool_);
      /* A reference, which the official compiler takes for whether it is
	 not null in the condition of a C for loop, as V's documentation
	 has it only in translated files.  */
      if (c.ok () && is_ptr_like (unalias (c.type))
	  && unalias (c.type)->kind != TK_NIL && !translated_code (fc))
	{
	  if (stricter_rule (s->expr->loc, Upstream::none,
			     "non-%<bool%> type %qs used as for condition",
			     c.type->name.c_str ()))
	    c = error_value ();
	  else
	    c = Value (build2 (NE_EXPR, boolean_type_node,
			       fold_convert (ptr_type_node, c.t),
			       null_pointer_node), bt.bool_);
	}
      if (c.ok ())
	{
	  c = convert_to (fc, c, bt.bool_, s->expr->loc);
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build1 (TRUTH_NOT_EXPR, boolean_type_node, c.t),
			  goto_label (brk), build_empty_stmt (s->loc)));
	}
    }
  LoopInfo li;
  li.label = s->label;
  li.break_label = brk;
  li.continue_label = cont;
  fc.loops.push_back (li);
  lower_loop_body (fc, s->body, cont);
  fc.loops.pop_back ();
  /* `for i := ...; i <= n; i++` on an unsigned i stops after its largest
     value, rather than wrapping around to go on for ever, and the same
     of `i >= n; i--` after zero, as with the official compiler.  */
  Expr *ce = s->expr ? strip_parens (s->expr) : nullptr;
  Expr *pe = s->post && s->post->kind == S_EXPR ? s->post->expr : nullptr;
  Expr *cv = ce && ce->kind == E_INFIX ? strip_parens (ce->a) : nullptr;
  if (cv && cv->kind == E_IDENT && pe && pe->kind == E_POSTFIX && pe->a
      && strip_parens (pe->a)->kind == E_IDENT
      && strip_parens (pe->a)->name == cv->name
      && ((ce->op == T_LE && pe->op == T_INC)
	  || (ce->op == T_GE && pe->op == T_DEC)))
    if (LocalVar *lv = fc.lookup_var (cv->name))
      {
	VType *u = lv->type ? unalias (lv->type) : nullptr;
	if (u && u->kind == TK_INT && !u->is_signed)
	  {
	    Value iv = lower_expr (fc, cv);
	    if (iv.ok ())
	      {
		tree it = TREE_TYPE (iv.t);
		tree lim = pe->op == T_INC ? TYPE_MAX_VALUE (it)
			   : TYPE_MIN_VALUE (it);
		fc.add (build3 (COND_EXPR, void_type_node,
				build2 (EQ_EXPR, boolean_type_node, iv.t,
					fold_convert (it, lim)),
				goto_label (brk), build_empty_stmt (s->loc)));
	      }
	  }
      }
  if (s->post)
    lower_stmt (fc, s->post);
  fc.add (goto_label (top));
  fc.add (label_stmt (brk));
  fc.pop_scope ();
}

/* The smart casts of the statements after `assert COND`, as with the
   official compiler: what COND narrows where it holds, unless it is
   itself a comparison of an option with none, which narrows nothing.  */

static void
assert_casts (FnCtx &fc, Expr *cond)
{
  if (cond->kind == E_INFIX && (cond->op == T_EQ || cond->op == T_NE)
      && (cond->a->kind == E_NONE || cond->b->kind == E_NONE
	  || cond->a->kind == E_NIL || cond->b->kind == E_NIL))
    return;
  extern void add_cond_smartcasts (FnCtx &fc, Expr *cond, bool when);
  fc.fallthrough_casts = true;
  add_cond_smartcasts (fc, cond, true);
  fc.fallthrough_casts = false;
}

static void
lower_for_cond (FnCtx &fc, Stmt *s)
{
  tree top = local_label (fc);
  tree brk = local_label (fc);
  fc.add (label_stmt (top));
  if (s->expr)
    {
      Value c = lower_expr (fc, s->expr, bt.bool_);
      if (c.ok ())
	{
	  c = convert_to (fc, c, bt.bool_, s->expr->loc);
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build1 (TRUTH_NOT_EXPR, boolean_type_node, c.t),
			  goto_label (brk), build_empty_stmt (s->loc)));
	}
    }
  LoopInfo li;
  li.label = s->label;
  li.break_label = brk;
  li.continue_label = top;
  fc.loops.push_back (li);
  /* As V's documentation has it, `for x is T {` narrows X in the body, as
     `if x is T {` does.  */
  fc.push_scope ();
  extern void add_cond_smartcasts (FnCtx &fc, Expr *cond, bool when);
  add_cond_smartcasts (fc, s->expr, true);
  tree b = lower_block (fc, s->body, true);
  fc.pop_scope ();
  fc.add (b);
  fc.loops.pop_back ();
  fc.add (goto_label (top));
  fc.add (label_stmt (brk));
}

/* The shared maps that nothing has locked in the expression E, not in
   the blocks in it, which are statements of their own.  */

static void
shared_maps_in (FnCtx &fc, Expr *e,
		std::vector<std::pair<std::string, location_t> > &out)
{
  if (!e)
    return;
  switch (e->kind)
    {
    case E_FN_LIT:
    case E_LOCK:
    case E_SELECT:
    case E_UNSAFE:
      return;
    case E_IDENT:
    case E_SELECTOR:
      {
	tree blk;
	std::string name;
	if (unlocked_shared_map (fc, e, &blk, &name))
	  {
	    for (auto &m : out)
	      if (m.first == name)
		return;
	    out.push_back (std::make_pair (name, e->loc));
	    return;
	  }
	break;
      }
    default:
      break;
    }
  shared_maps_in (fc, e->a, out);
  shared_maps_in (fc, e->b, out);
  shared_maps_in (fc, e->c, out);
  for (Expr *x : e->args)
    shared_maps_in (fc, x, out);
  for (auto &br : e->ifs)
    shared_maps_in (fc, br.cond, out);
}

/* The shared map that nothing has locked that the statement S changes,
   when S is one of the statements that lock it by themselves for their
   whole run: an assignment to an element, `++`, `--` and `<<` on one,
   and `delete` and `clear`.  */

static bool
self_locking_write (FnCtx &fc, Stmt *s, tree *blk, std::string *name)
{
  auto variable = [] (Expr *x) {
    return strip_parens (x)->kind == E_IDENT;
  };
  auto element = [&] (Expr *x) {
    while (x)
      {
	bool arr = false;
	if (x->kind == E_INDEX && !(x->b && x->b->kind == E_RANGE)
	    && unlocked_shared_map (fc, x->a, blk, name, &arr))
	  {
	    /* As with the official compiler, an element of a shared array
	       is assigned only in a lock block.  */
	    return !arr || (s->kind != S_ASSIGN && variable (x->a));
	  }
	if (x->kind != E_INDEX && x->kind != E_SELECTOR && x->kind != E_PAREN)
	  return false;
	x = x->a;
      }
    return false;
  };
  if (s->kind == S_ASSIGN)
    {
      for (Expr *l : s->lhs)
	if (element (l))
	  return true;
      return false;
    }
  if (s->kind != S_EXPR || !s->expr)
    return false;
  Expr *e = s->expr;
  bool arr = false;
  if (e->kind == E_POSTFIX || (e->kind == E_INFIX && e->op == T_SHL))
    return element (e->a)
	   /* Appending to a shared array, as with the official compiler only
	      to a variable.  */
	   || (e->kind == E_INFIX && variable (e->a)
	       && unlocked_shared_map (fc, e->a, blk, name));
  return e->kind == E_CALL && e->a && e->a->kind == E_SELECTOR
	 && (e->a->name == "delete" || e->a->name == "clear")
	 && unlocked_shared_map (fc, e->a->a, blk, name, &arr) && !arr;
}

/* Lower the statement S if it uses shared maps that nothing has locked
   in a way that needs it: a statement uses one at most, and a statement
   that changes one locks it for its whole run.  */

static bool
lower_shared_map_stmt (FnCtx &fc, Stmt *s)
{
  if (fc.discard)
    return false;
  std::vector<std::pair<std::string, location_t> > maps;
  switch (s->kind)
    {
    case S_EXPR:
    case S_DECL:
    case S_ASSIGN:
    case S_RETURN:
      for (Expr *x : s->lhs)
	shared_maps_in (fc, x, maps);
      for (Expr *x : s->rhs)
	shared_maps_in (fc, x, maps);
      shared_maps_in (fc, s->expr, maps);
      break;
    default:
      return false;
    }
  tree blk;
  std::string name;
  if (maps.size () > 1)
    {
      /* The official V compiler only refuses a statement that changes
	 one of them: the others lock themselves one by one.  */
      bool changes = self_locking_write (fc, s, &blk, &name);
      if (!stricter_rule (maps[1].second, changes ? Upstream::error
			  : Upstream::none, "%qs is %<shared%> and cannot be "
			  "locked automatically while %qs is; use %<lock %s, "
			  "%s {...}%> or a separate statement",
			  maps[1].first.c_str (), maps[0].first.c_str (),
			  maps[0].first.c_str (), maps[1].first.c_str ()))
	return false;
      /* A declaration only reads them, one by one: let it declare what it
	 declares.  */
      return s->kind != S_DECL;
    }
  if (maps.empty () || !self_locking_write (fc, s, &blk, &name))
    return false;
  /* In a lock block, that would be one in another, which the official compiler
     refuses but for increments.  */
  if (!s->expr || s->expr->kind != E_POSTFIX)
    for (auto &sc : fc.scopes)
      if (!sc.locked.empty ())
	{
	  error_at (s->loc, "%qs is %<shared%> and cannot be locked "
		    "automatically in a %<lock%> or %<rlock%> block, which "
		    "needs to lock it too", name.c_str ());
	  return true;
	}
  with_shared_locked (fc, blk, name, false, [&] () {
    lower_stmt (fc, s);
    return Value (build_empty_stmt (s->loc), bt.void_);
  });
  return true;
}

void
lower_stmt (FnCtx &fc, Stmt *s)
{
  OtherPlaces others (fc);
  if (lower_shared_map_stmt (fc, s))
    return;
  location_t saved_loc = input_location;
  if (s->loc != UNKNOWN_LOCATION)
    input_location = s->loc;
  switch (s->kind)
    {
    case S_EMPTY:
      break;
    case S_STRUCT:
      lower_local_struct (fc, s);
      break;
    case S_EXPR:
      {
	Expr *e = s->expr;
	discard_threads (e);
	if (e->kind == E_IF)
	  {
	    if (e->is_comptime)
	      {
		/* Statement $if is handled via S_COMPTIME_IF; an expression
		   $if used as a statement is the same.  */
		lower_if (fc, e, nullptr, true);
		break;
	      }
	    lower_if (fc, e, nullptr, true);
	    break;
	  }
	if (e->kind == E_MATCH)
	  {
	    lower_match (fc, e, nullptr, true);
	    break;
	  }
	if (e->kind == E_SELECT)
	  {
	    extern Value lower_select (FnCtx &fc, Expr *e, bool is_stmt);
	    lower_select (fc, e, true);
	    break;
	  }
	Expr *saved_unused = fc.unused_value;
	if (has_value_block (e))
	  fc.unused_value = e;
	Value v = lower_expr (fc, e);
	fc.unused_value = saved_unused;
	if (v.t && v.t != error_mark_node)
	  {
	    tree t = v.t;
	    if (!refuse_unused_value (fc, e, v)
		&& TREE_CODE (t) != CALL_EXPR && !TREE_SIDE_EFFECTS (t)
		&& v.type && v.type->kind != TK_VOID && !v.noreturn
		&& e->kind != E_UNSAFE && e->kind != E_LOCK
		&& e->kind != E_SELECT && e->kind != E_OR)
	      warning_at (e->loc, OPT_Wunused_value,
			  "expression result unused");
	    fc.add (t);
	  }
	break;
      }
    case S_DECL:
      lower_decl_stmt (fc, s);
      break;
    case S_ASSIGN:
      lower_assign_stmt (fc, s);
      break;
    case S_RETURN:
      {
	VType *rt_ = fc.ret ? fc.ret : bt.void_;
	if (fc.in_defer)
	  {
	    error_at (s->loc, "%<return%> is not allowed inside %<defer%>");
	    break;
	  }
	/* As with the official compiler, the address of an immutable
	   variable that a `for ... in` of the function binds, which may be
	   on the stack, is returned only in unsafe code.  */
	if (s->rhs.size () == 1 && !fc.unsafe_depth)
	  {
	    Expr *sx = strip_parens (s->rhs[0]);
	    if (sx && sx->kind == E_PREFIX && sx->op == T_AMP && sx->a
		&& sx->a->kind == E_IDENT)
	      {
		LocalVar *lv = fc.lookup_var (sx->a->name);
		if (lv && !lv->is_mut && binds_for_in (fc.body, sx->a->name))
		  error_at (sx->a->loc, "%qs cannot be returned outside "
			    "%<unsafe%> blocks as it might refer to an object "
			    "stored on stack; declare it mutable",
			    sx->a->name.c_str ());
	      }
	  }
	/* As with the official compiler, a function that is not generic
	   returns no reference to the struct that a `mut p T` parameter
	   names by the name alone outside unsafe code, unless the struct is
	   a @[heap] one; nor does it, or an assignment, take a value that a
	   branch gives for a reference.  */
	if (s->rhs.size () == 1 && rt_ && unalias (rt_)->kind == TK_PTR
	    && fc.subst.empty () && !fc.unsafe_depth)
	  {
	    Expr *sx = strip_parens (s->rhs[0]);
	    LocalVar *lv = sx && sx->kind == E_IDENT
			   ? fc.lookup_var (sx->name) : nullptr;
	    VType *lu = lv && lv->is_mut_param && lv->is_param && lv->type
			? unalias (lv->type) : nullptr;
	    if (lu && lu->kind == TK_STRUCT && lu->st
		&& unalias (unalias (rt_)->elem) == lu)
	      {
		resolve_struct (lu);
		if (!lu->st->is_heap)
		  error_at (sx->loc, "%qs cannot be referenced outside "
			    "%<unsafe%> blocks as it might be stored on stack; "
			    "consider declaring %qs as %<@[heap]%>",
			    sx->name.c_str (), type_name (lv->type).c_str ());
	      }
	  }
	/* As with the official compiler, a method with a `mut` receiver of
	   a local variable or parameter taken as a value is not returned.  */
	for (Expr *x : s->rhs)
	  {
	    Expr *sx = strip_parens (x);
	    if (!sx || sx->kind != E_SELECTOR || !sx->a
		|| !mut_method_name_p (sx->name, false))
	      continue;
	    Expr *root = sx->a;
	    while (root && (root->kind == E_SELECTOR || root->kind == E_PAREN))
	      root = root->a;
	    LocalVar *lv = root && root->kind == E_IDENT
			   ? fc.lookup_var (root->name) : nullptr;
	    if (!lv || lv->captured)
	      continue;
	    VType *ot = expr_type_quiet (fc, sx->a);
	    while (ot && unalias (ot)->kind == TK_PTR)
	      ot = unalias (ot)->elem;
	    /* A field of the name is read instead.  */
	    VType *ou = ot ? unalias (ot) : nullptr;
	    bool field = false;
	    if (ou && ou->kind == TK_STRUCT)
	      {
		resolve_struct (ou);
		for (auto &f : ou->st->fields)
		  if (f.name == sx->name)
		    field = true;
	      }
	    if (field)
	      continue;
	    VType *found = nullptr;
	    FnInfo *mm = ot ? find_method (ot, sx->name, &found) : nullptr;
	    if (mm && mm->recv_mut)
	      error_at (sx->loc, "a method value with a mutable local receiver "
			"cannot escape its call site");
	  }
	if (s->rhs.empty ())
	  {
	    if (rt_->kind == TK_VOID)
	      fc.add (build_return (fc, NULL_TREE));
	    else if (rt_->kind == TK_OPTION || rt_->kind == TK_RESULT)
	      {
		if (unalias (rt_->elem)->kind != TK_VOID)
		  error_at (s->loc, "missing return value");
		Value ok = wrap_option (fc, Value (NULL_TREE, bt.void_), rt_,
					s->loc);
		fc.add (build_return (fc, ok.t));
	      }
	    else
	      error_at (s->loc, "missing return value of type %qs",
			rt_->name.c_str ());
	    break;
	  }
	Value v;
	/* As with the official compiler, a function that returns an option
	   of several values returns none when all of them are none.  */
	bool all_none = s->rhs.size () > 1
			&& unalias (rt_)->kind == TK_OPTION;
	for (Expr *x : s->rhs)
	  if (all_none && strip_parens (x)->kind != E_NONE)
	    all_none = false;
	if (all_none)
	  {
	    Stmt one = *s;
	    one.rhs.assign (1, s->rhs[0]);
	    lower_stmt (fc, &one);
	    break;
	  }
	if (s->rhs.size () > 1)
	  {
	    /* Multiple return values.  */
	    VType *tt = rt_;
	    if (tt->kind == TK_OPTION || tt->kind == TK_RESULT)
	      tt = tt->elem;
	    tt = unalias (tt);
	    if (tt->kind != TK_TUPLE || tt->elems.size () != s->rhs.size ())
	      {
		error_at (s->loc, "function returns %qs, not %u values",
			  rt_->name.c_str (), (unsigned) s->rhs.size ());
		break;
	      }
	    tree gt = gcc_type (tt);
	    vec<constructor_elt, va_gc> *ce = NULL;
	    tree f = TYPE_FIELDS (gt);
	    bool bad = false;
	    for (size_t i = 0; i < s->rhs.size (); i++, f = DECL_CHAIN (f))
	      {
		Value x = returned_place (fc, s->rhs[i], tt->elems[i]);
		if (!x.type)
		  x = lower_expr (fc, s->rhs[i], tt->elems[i]);
		x = returned_reference (fc, s->rhs[i], x, tt->elems[i], true);
		x = convert_to (fc, x, tt->elems[i], s->rhs[i]->loc,
				"return value");
		if (!x.ok ())
		  {
		    bad = true;
		    continue;
		  }
		/* A later value may replace what this one is in, such as
		   the payload of a sum.  */
		if (later_changes (s->rhs, i))
		  x.t = read_now (fc, x.t);
		CONSTRUCTOR_APPEND_ELT (ce, f, x.t);
	      }
	    if (bad)
	      break;
	    v = Value (build_constructor (gt, ce), tt);
	  }
	else
	  {
	    VType *want = rt_;
	    Expr *saved_rv = fc.return_value;
	    fc.return_value = s->rhs[0];
	    bool saved_rm = fc.returned_match;
	    fc.returned_match = strip_parens (s->rhs[0])->kind == E_MATCH;
	    v = returned_place (fc, s->rhs[0], want);
	    if (!v.type)
	      v = lower_expr (fc, s->rhs[0], want);
	    fc.returned_match = saved_rm;
	    fc.return_value = saved_rv;
	    if (!v.ok ())
	      break;
	    if (v.noreturn)
	      {
		fc.add (v.t);
		break;
	      }
	  }
	if (rt_->kind == TK_VOID)
	  {
	    if (v.type->kind != TK_VOID)
	      error_at (s->loc, "function does not return a value");
	    fc.add (v.t);
	    fc.add (build_return (fc, NULL_TREE));
	    break;
	  }
	if (returns_failure (fc, s->rhs[0], rt_))
	  v = result_error (fc, v, rt_, s->loc);
	else
	  {
	    v = returned_reference (fc, s->rhs[0], v, rt_, false);
	    v = convert_to (fc, v, rt_, s->loc, "return value");
	  }
	if (!v.ok ())
	  break;
	fc.add (build_return (fc, v.t));
	break;
      }
    case S_BREAK:
    case S_CONTINUE:
      {
	LoopInfo *li = find_loop (fc, s->label, s->loc);
	if (li)
	  fc.add (goto_label (s->kind == S_BREAK ? li->break_label
				: li->continue_label));
	break;
      }
    case S_FOR:
      {
	tree top = local_label (fc);
	tree brk = local_label (fc);
	fc.add (label_stmt (top));
	LoopInfo li;
	li.label = s->label;
	li.break_label = brk;
	li.continue_label = top;
	fc.loops.push_back (li);
	fc.add (lower_block (fc, s->body, true));
	fc.loops.pop_back ();
	fc.add (goto_label (top));
	fc.add (label_stmt (brk));
	break;
      }
    case S_FOR_COND:
      lower_for_cond (fc, s);
      break;
    case S_FOR_C:
      lower_for_c (fc, s);
      break;
    case S_FOR_IN:
      lower_for_in (fc, s);
      break;
    case S_BLOCK:
      if (s->label == "#noscope" || s->label == "#label-for")
	{
	  for (auto *x : s->body->stmts)
	    lower_stmt (fc, x);
	  break;
	}
      if (s->is_unsafe)
	fc.unsafe_depth++;
      fc.add (lower_block (fc, s->body));
      if (s->is_unsafe)
	fc.unsafe_depth--;
      break;
    case S_DEFER:
      /* Handled by lower_stmts.  */
      {
	std::vector<Stmt *> one (1, s);
	lower_stmts (fc, one, 0);
      }
      break;
    case S_ASSERT:
      {
	/* As with the official compiler, an assert narrows what it tests
	   with `is` for the statements after it, whose smart casts are
	   checked as they are read, also where asserts are not.  */
	extern void add_cond_smartcasts (FnCtx &fc, Expr *cond, bool when);
	if (!flag_assert && !flag_v_test)
	  {
	    assert_casts (fc, s->expr);
	    break;
	  }
	Expr *e = s->expr;
	/* Evaluate comparison operands separately to report them.  */
	Value left, right;
	Value cond;
	bool is_cmp = e->kind == E_INFIX
		      && (e->op == T_EQ || e->op == T_NE || e->op == T_LT
			  || e->op == T_LE || e->op == T_GT || e->op == T_GE);
	if (is_cmp)
	  {
	    /* The operands typed as in a comparison anywhere else.  */
	    size_t n_null_ok = fc.null_ok.size ();
	    if (e->op == T_EQ || e->op == T_NE)
	      {
		fc.null_ok.push_back (strip_parens (e->a));
		fc.null_ok.push_back (strip_parens (e->b));
	      }
	    infix_operands (fc, e, nullptr, left, right);
	    fc.null_ok.resize (n_null_ok);
	    if (!left.ok () || !right.ok ())
	      break;
	    left.t = save_to_tmp (fc, left.t);
	    right.t = save_to_tmp (fc, right.t);
	    cond = compare_narrowed_sum (fc, e, left, right);
	    if (!cond.t)
	      cond = build_binop (fc, e->op, left, right, e->loc);
	  }
	else
	  cond = lower_expr (fc, e, bt.bool_);
	if (!cond.ok ())
	  break;
	cond = convert_to (fc, cond, bt.bool_, e->loc);
	if (!cond.ok ())
	  break;
	fc.push_stmts ();
	tree ls = build_v_string ("");
	tree rs = build_v_string ("");
	int has_lr = 0;
	if (is_cmp)
	  {
	    Value lstr = to_string (fc, left, e->loc, true);
	    Value rstr = to_string (fc, right, e->loc, true);
	    if (lstr.ok () && rstr.ok ())
	      {
		ls = lstr.t;
		rs = rstr.t;
		has_lr = 1;
	      }
	  }
	tree msg = build_v_string ("");
	if (s->msg)
	  {
	    Value m = lower_expr (fc, s->msg, bt.string);
	    if (m.ok ())
	      {
		m = to_string (fc, m, s->msg->loc);
		if (m.ok ())
		  msg = m.t;
		has_lr |= 2;
	      }
	  }
	bool cont = fc.fn && fc.fn->decl
		    && find_attr (fc.fn->decl->attrs, "assert_continues");
	std::string file = loc_file (s->loc);
	fc.add (build_call_n (rt ("__v_assert_failed"), 10,
			      build_v_string (file),
			      isize_cst (loc_line (s->loc)),
			      build_v_string (fn_display_name (fc)),
			      /* V writes the message too: `assert x == 6, 'msg'`.  */
			      build_v_string (s->msg ? expr_to_string (e) + ", "
						       + expr_to_string (s->msg)
					      : expr_to_string (e)),
			      build_v_string (is_cmp ? expr_to_string (e->a)
					      : std::string ()),
			      ls,
			      build_v_string (is_cmp ? expr_to_string (e->b)
					      : std::string ()),
			      rs, msg,
			      build_int_cst (integer_type_node,
					     has_lr | (cont ? 4 : 0))));
	tree fail = fc.pop_stmts ();
	fc.add (build3 (COND_EXPR, void_type_node,
			build1 (TRUTH_NOT_EXPR, boolean_type_node, cond.t),
			fail, build_empty_stmt (s->loc)));
	assert_casts (fc, s->expr);
	break;
      }
    case S_GOTO:
      {
	if (fc.before_vinit && fc.before_vinit_end && !fc.discard)
	  error_at (s->loc, "%<goto%> cannot be used before the call of "
		    "%<C._vinit_caller()%>, which it could skip");
	tree &l = fc.labels[s->label];
	if (!l)
	  {
	    l = build_decl (s->loc, LABEL_DECL,
			    get_identifier (s->label.c_str ()), void_type_node);
	    DECL_CONTEXT (l) = fc.fndecl;
	  }
	if (fc.unsafe_depth == 0)
	  error_at (s->loc, "%<goto%> requires an %<unsafe%> block");
	fc.gotos.emplace (s->label, s->loc);
	fc.add (goto_label (l));
	break;
      }
    case S_LABEL:
      {
	tree &l = fc.labels[s->label];
	if (!l)
	  {
	    l = build_decl (s->loc, LABEL_DECL,
			    get_identifier (s->label.c_str ()), void_type_node);
	    DECL_CONTEXT (l) = fc.fndecl;
	  }
	fc.placed_labels.insert (s->label);
	fc.add (label_stmt (l));
	break;
      }
    case S_COMPTIME_IF:
      lower_comptime_if (fc, s);
      break;
    case S_COMPTIME_FOR:
      lower_comptime_for (fc, s);
      break;
    case S_ASM:
      if (tree t = ctfe_forbid (fc, s->loc, "run assembly"))
	fc.add (t);
      lower_asm (fc, s);
      break;
    case S_HASH:
      error_at (s->loc, "%<#%> directives are not supported");
      break;
    case S_LOCK:
      break;
    }
  input_location = saved_loc;
}

/* for ... in ...  */

static void
for_loop_frame (FnCtx &fc, Stmt *s, tree &top, tree &brk, tree &cont)
{
  top = local_label (fc);
  brk = local_label (fc);
  cont = local_label (fc);
  LoopInfo li;
  li.label = s->label;
  li.break_label = brk;
  li.continue_label = cont;
  fc.loops.push_back (li);
}


/* Whether BLOCK calls MAP.delete(...), MAP being the text of an
   expression.  */

static bool
body_deletes_from (Block *block, const std::string &map)
{
  bool found = false;
  std::function<void (Expr *)> ex;
  std::function<void (Stmt *)> st;
  std::function<void (Block *)> bl = [&] (Block *b) {
    if (b)
      for (auto *x : b->stmts)
	st (x);
  };
  ex = [&] (Expr *e) {
    if (!e || found)
      return;
    if (e->kind == E_CALL && e->a && e->a->kind == E_SELECTOR
	&& e->a->name == "delete" && e->a->a
	&& expr_to_string (e->a->a) == map)
      {
	found = true;
	return;
      }
    ex (e->a);
    ex (e->b);
    ex (e->c);
    for (auto *x : e->args)
      ex (x);
    for (auto *x : e->rargs)
      ex (x);
    for (auto &br : e->ifs)
      {
	ex (br.cond);
	bl (br.body);
      }
    for (auto &mb : e->matches)
      bl (mb.body);
    bl (e->block);
  };
  st = [&] (Stmt *x) {
    if (!x || found)
      return;
    for (auto *y : x->lhs)
      ex (y);
    for (auto *y : x->rhs)
      ex (y);
    ex (x->expr);
    st (x->init);
    st (x->post);
    bl (x->body);
    st (x->else_stmt);
  };
  bl (block);
  return found;
}

/* Whether E, returned from a function of FC that returns RT, is its
   failure where the value would be a successful payload: in a function
   that returns !IError, as with the official V compiler, a call of the
   builtin error() or error_with_code(), and the err of an or block are
   failures, and other errors payloads.  */

bool
returns_failure (FnCtx &fc, Expr *e, VType *rt)
{
  VType *ur = unalias (rt);
  if (ur->kind != TK_RESULT || !bt.ierror
      || unalias (ur->elem) != unalias (bt.ierror))
    return false;
  while (e && e->kind == E_PAREN)
    e = e->a;
  if (!e)
    return false;
  /* An `error(...)` that is the value of an unsafe block; not an `err`
     there, which the block may declare.  */
  if (e->kind == E_UNSAFE && e->block && !e->block->stmts.empty ()
      && e->block->stmts.back ()->kind == S_EXPR)
    {
      Expr *x = strip_parens (e->block->stmts.back ()->expr);
      return x && x->kind == E_CALL && returns_failure (fc, x, rt);
    }
  if (e->kind == E_IDENT && e->name == "err")
    {
      LocalVar *lv = fc.lookup_var (e->name);
      return lv && lv->implicit;
    }
  if (e->kind == E_CALL && e->a && e->a->kind == E_IDENT
      && (e->a->name == "error" || e->a->name == "error_with_code")
      && !fc.lookup_var (e->a->name))
    return !fc.mod || fc.mod == comp.builtin
	   || !fc.mod->fns.count (e->a->name);
  return false;
}

/* Check the variable of the for-in statement S, its key if KEY, of type
   T, and return where it is declared.  */

static location_t
loop_var (FnCtx &fc, Stmt *s, bool key, VType *t)
{
  const std::string &n = key ? s->key_var : s->val_var;
  location_t l = key ? s->key_loc : s->val_loc;
  check_shadowing (fc, n, l, ShadowKind::loop, t);
  if (!fc.discard)
    check_declared_name (fc.file, n, "variable name", l, false);
  return l != UNKNOWN_LOCATION ? l : s->loc;
}

/* The array or string V, as a loop over its elements reads it each time: as
   with the official compiler, the loop goes on over the elements that its
   body appends, and stops where the body removes them.  What is in a sum or
   an option, whose value the body may replace by one of another type, is
   copied before the loop.  */

static tree
looped_place (FnCtx &fc, Value v)
{
  if (!v.lvalue || DECL_P (v.t) || v.held_in || v.sum_payload || v.mut_opt
      || unaligned_place_p (v.t) || fc.discard)
    return save_to_tmp (fc, v.t);
  return build_simple_mem_ref (save_to_tmp (fc, addr_of (fc, v)));
}

static void
lower_for_in (FnCtx &fc, Stmt *s)
{
  Expr *it = s->expr;
  fc.push_scope ();
  /* Range: for i in a .. b  */
  if (it->kind == E_RANGE)
    {
      Value lo = lower_expr (fc, it->a);
      Value hi = lower_expr (fc, it->b, lo.ok () ? lo.type : nullptr);
      if (!lo.ok () || !hi.ok ())
	{
	  fc.pop_scope ();
	  return;
	}
      VType *t = lo.type;
      if (t->kind == TK_INT_LIT)
	t = hi.type->kind == TK_INT_LIT ? bt.int_ : hi.type;
      for (int i = 0; i < 2; i++)
	{
	  const Value &b = i ? hi : lo;
	  if (is_integer (b.type) && !unalias (b.type)->is_char)
	    continue;
	  error_at ((i ? it->b : it->a)->loc, "the bounds of a range must be "
		    "integers, not %qs", b.type->name.c_str ());
	  fc.pop_scope ();
	  return;
	}
      lo = convert_to (fc, lo, t, it->loc);
      if (hi.type->kind == TK_INT_LIT)
	hi = convert_to (fc, hi, t, it->loc);
      if (!lo.ok () || !hi.ok ())
	{
	  fc.pop_scope ();
	  return;
	}
      tree gt = gcc_type (t);
      tree idx = fc.tmp (gt);
      fc.add (build2 (MODIFY_EXPR, gt, idx, lo.t));
      Value end (save_to_tmp (fc, hi.t), hi.type);
      tree top, brk, cont;
      for_loop_frame (fc, s, top, brk, cont);
      fc.add (label_stmt (top));
      fc.add (build3 (COND_EXPR, void_type_node,
		      range_ended (fc, Value (idx, t), end),
		      goto_label (brk), build_empty_stmt (s->loc)));
      fc.push_scope ();
      if (!s->val_var.empty () && s->val_var != "_")
	if (LocalVar *rv = declare_local (fc, s->val_var, t, idx, s->val_mut,
					  loop_var (fc, s, false, t)))
	  rv->is_range = true;
      fc.add (lower_block (fc, s->body, true));
      fc.pop_scope ();
      fc.add (label_stmt (cont));
      fc.add (build2 (MODIFY_EXPR, gt, idx,
		      build2 (PLUS_EXPR, gt, idx, build_int_cst (gt, 1))));
      fc.add (goto_label (top));
      fc.add (label_stmt (brk));
      fc.loops.pop_back ();
      fc.pop_scope ();
      return;
    }
  /* Reference iteration: for x in &arr  */
  bool by_ref = false;
  Expr *src = it;
  if (src->kind == E_PREFIX && src->op == T_AMP)
    {
      by_ref = true;
      src = src->a;
      if (!fixed_array_ref_ok (fc, src))
	{
	  fc.pop_scope ();
	  return;
	}
    }
  Value coll;
  bool need_lvalue = s->val_mut || by_ref;
  /* The official compiler takes a slice of what is in parentheses for a
     copy, whatever it is of.  */
  bool slice_copy = flag_v_issue_compatible && s->val_mut && !by_ref
		    && src->kind == E_INDEX && src->b
		    && src->b->kind == E_RANGE && src->a->kind == E_PAREN;
  if (need_lvalue && !slice_copy)
    coll = lower_lvalue (fc, src);
  else
    coll = lower_expr (fc, src);
  if (!coll.ok ())
    {
      fc.pop_scope ();
      return;
    }
  VType *ct = unalias (coll.type);
  /* As with the official compiler, an option of an array gives the
     elements of the array that it holds, and none nothing.  */
  if (ct->kind == TK_OPTION && !by_ref
      && (unalias (ct->elem)->kind == TK_ARRAY
	  || unalias (ct->elem)->kind == TK_FIXED))
    {
      /* As with the official compiler, each iteration over the array that
	 an option variable holds, or a `mut a ?[]T` parameter refers to,
	 reads the option again: a new array is the one that goes on, and
	 none ends the loop.  */
      tree place = NULL_TREE;
      bool again = coll.lvalue && unalias (ct->elem)->kind == TK_ARRAY;
      if (again)
	{
	  tree at = gcc_type (ct->elem), none = fc.tmp (at), cond, held;
	  v_mark_addressable (none);
	  fc.add (build2 (MODIFY_EXPR, at, none, zero_val (ct->elem).t));
	  if (coll.mut_opt)
	    {
	      held = mut_opt_value (coll.mut_opt, coll.type);
	      cond = build2 (NE_EXPR, boolean_type_node, held,
			     build_zero_cst (TREE_TYPE (held)));
	    }
	  else
	    {
	      tree h = save_to_tmp (fc, addr_of (fc, coll));
	      tree m = build_simple_mem_ref (h);
	      held = build_fold_addr_expr (opt_data (m));
	      cond = build2 (EQ_EXPR, boolean_type_node, opt_state (m),
			     build_int_cst (unsigned_char_type_node, 0));
	    }
	  place = build3 (COND_EXPR, TREE_TYPE (held), cond, held,
			  build_fold_addr_expr (none));
	}
      else if (need_lvalue && coll.mut_opt)
	place = mut_opt_payload (fc, coll.mut_opt, coll.type);
      tree o = need_lvalue || again ? coll.t : save_to_tmp (fc, coll.t);
      static unsigned counter;
      std::string name = "\x01" "forin" + std::to_string (counter++);
      fc.push_stmts ();
      fc.push_scope ();
      LocalVar *elv = fc.declare (name, ct->elem,
				  place ? place : opt_data (o), s->val_mut,
				  it->loc);
      elv->implicit = true;
      elv->is_ref = place != NULL_TREE;
      Expr *id = new Expr ();
      id->kind = E_IDENT;
      id->name = name;
      id->loc = it->loc;
      Stmt inner = *s;
      inner.expr = id;
      lower_for_in (fc, &inner);
      fc.pop_scope ();
      tree loop = fc.pop_stmts ();
      if (again)
	fc.add (loop);
      else
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (EQ_EXPR, boolean_type_node, opt_state (o),
				build_int_cst (unsigned_char_type_node, 0)),
			loop, build_empty_stmt (s->loc)));
      fc.pop_scope ();
      return;
    }
  if (ct->kind == TK_PTR && (unalias (ct->elem)->kind == TK_ARRAY
			     || unalias (ct->elem)->kind == TK_MAP
			     || unalias (ct->elem)->kind == TK_FIXED))
    {
      /* As with the official compiler, a reference to a collection gives
	 references to its elements, as `&coll` does, except a mut
	 parameter, which iterates its values.  */
      Expr *sx = strip_parens (src);
      LocalVar *lv = sx->kind == E_IDENT ? fc.lookup_var (sx->name)
					  : nullptr;
      if (!(lv && lv->is_mut_param && lv->is_param))
	by_ref = true;
      coll = deref_place (coll);
      ct = unalias (coll.type);
      need_lvalue = true;
    }
  /* As V's documentation has it, changing the elements while looping needs
     a mutable collection; not an iterator, which is copied.  */
  if (s->val_mut && ct->kind == TK_STRING && !translated_code (fc))
    {
      error_at (src->loc, "string type is immutable, it cannot be changed");
      return;
    }
  if (s->val_mut && fc.unsafe_depth == 0 && !fc.discard
      && (ct->kind == TK_ARRAY || ct->kind == TK_FIXED || ct->kind == TK_MAP
	  || ct->kind == TK_STRING || !own_next (coll.type)))
    {
      /* The official compiler checks neither constants nor the immutable
	 fields of mutable structs.  */
      Expr *sx = strip_parens (src);
      bool is_const = sx->kind == E_IDENT && !fc.lookup_var (sx->name)
		      && fc.mod && !find_global (fc.mod, sx->name);
      if (coll.lvalue && !coll.is_mut && !slice_copy)
	unsafe_rule (fc, src->loc, is_const || coll.imm_field ? Upstream::none
		     : Upstream::error,
		     "%qs is immutable, it cannot be changed",
		     expr_to_string (src).c_str ());
      check_alias_elements (fc, src);
    }
  tree top, brk, cont;
  if (ct->kind == TK_ARRAY || ct->kind == TK_FIXED || ct->kind == TK_STRING)
    {
      tree it_gt = v_int_type ();
      tree idx = fc.tmp (it_gt);
      fc.add (build2 (MODIFY_EXPR, it_gt, idx, build_int_cst (it_gt, 0)));
      tree len;
      tree base;	/* For arrays: header copy or pointer to it.  */
      VType *elem;
      if (ct->kind == TK_FIXED)
	{
	  elem = ct->elem;
	  len = build_int_cst (it_gt, ct->len);
	  if (need_lvalue && coll.held_in && !flag_v_issue_compatible
	      && fc.unsafe_depth == 0)
	    {
	      if (s->val_mut)
		unsafe_rule (fc, src->loc, Upstream::none, "the elements of a "
			     "fixed array that a sum type or an option holds "
			     "cannot be changed in a loop outside "
			     "%<unsafe%>, which may replace it");
	      coll.lvalue = false;
	      coll.t = save_to_tmp (fc, coll.t);
	    }
	  /* What a call gives lives on the heap too where the address of an
	     element is taken.  */
	  if (need_lvalue && s->val_mut && !coll.lvalue && heap_locals
	      && (mentions_heap_name (*heap_locals, s->val_var)
		  || heap_locals->count ("\x01in " + s->val_var)))
	    base = heap_box (fc, coll).t;
	  else if (need_lvalue)
	    base = save_to_tmp (fc, build_fold_addr_expr (coll.t));
	  else
	    base = save_to_tmp (fc, coll.t);
	}
      else if (ct->kind == TK_STRING)
	{
	  elem = bt.u8;
	  base = looped_place (fc, coll);
	  len = str_field (base, "len");
	}
      else
	{
	  elem = ct->elem;
	  /* That of an option is read each time (see above).  */
	  bool again = src->kind == E_IDENT && src->name[0] == '\x01';
	  base = again ? coll.t : looped_place (fc, coll);
	  len = arr_field (base, "len");
	}
      for_loop_frame (fc, s, top, brk, cont);
      fc.add (label_stmt (top));
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (GE_EXPR, boolean_type_node, idx, len),
		      goto_label (brk), build_empty_stmt (s->loc)));
      fc.push_scope ();
      if (!s->key_var.empty () && s->key_var != "_")
	declare_local (fc, s->key_var, bt.int_, idx, false,
		       loop_var (fc, s, true, bt.int_));
      /* As with the official compiler, and as for maps, the elements of
	 an array that are references or options stay of their type in
	 `for x in &arr`: a reference to an array of them iterates again
	 by reference.  */
      bool kept = false;
      if (by_ref && ct->kind != TK_STRING
	  && (unalias (elem)->kind == TK_PTR
	      || unalias (elem)->kind == TK_OPTION))
	{
	  by_ref = false;
	  kept = true;
	}
      if (!s->val_var.empty () && s->val_var != "_")
	{
	  tree elt;
	  tree egt = gcc_type (elem);
	  if (ct->kind == TK_FIXED)
	    {
	      tree arr = need_lvalue ? build_simple_mem_ref (base) : base;
	      elt = build4 (ARRAY_REF, egt, arr, idx, NULL_TREE, NULL_TREE);
	    }
	  else if (ct->kind == TK_STRING)
	    elt = fold_convert (egt, build_simple_mem_ref
				(fold_build_pointer_plus
				 (str_field (base, "str"), idx)));
	  else
	    elt = build_simple_mem_ref
		    (fold_build_pointer_plus
		     (fold_convert (build_pointer_type (egt),
				    arr_field (base, "data")),
		      fold_build2 (MULT_EXPR, sizetype,
				   fold_convert (sizetype, idx),
				   TYPE_SIZE_UNIT (egt))));
	  /* `for mut x in &arr` of such elements: a copy that may be
	     changed, as with the official compiler.  */
	  if (kept && s->val_mut)
	    declare_local (fc, s->val_var, elem, elt, true,
			   loop_var (fc, s, false, elem));
	  else if (s->val_mut || by_ref)
	    {
	      tree pt = build_pointer_type (egt);
	      tree p = fc.make_var (pt, s->val_var.c_str ());
	      fc.add (build2 (MODIFY_EXPR, pt, p, build_fold_addr_expr (elt)));
	      /* As with the official compiler, `for mut x in &arr` too
		 gives a reference, which can be changed.  */
	      if (by_ref)
		{
		  LocalVar *lv = fc.declare (s->val_var, ptr_to (elem), p,
					     s->val_mut,
					     loop_var (fc, s, false,
						       ptr_to (elem)));
		  lv->auto_deref = s->val_mut;
		  lv->elem_ref = 1;
		}
	      else
		{
		  LocalVar *lv = fc.declare (s->val_var, elem, p, true,
					     loop_var (fc, s, false, elem));
		  lv->is_ref = true;
		  lv->is_mut_param = true;
		}
	    }
	  else
	    declare_local (fc, s->val_var, elem, elt, false,
			   loop_var (fc, s, false, elem));
	}
      fc.add (lower_block (fc, s->body, true));
      fc.pop_scope ();
      fc.add (label_stmt (cont));
      fc.add (build2 (MODIFY_EXPR, it_gt, idx,
		      build2 (PLUS_EXPR, it_gt, idx,
			      build_int_cst (it_gt, 1))));
      fc.add (goto_label (top));
      fc.add (label_stmt (brk));
      fc.loops.pop_back ();
      fc.pop_scope ();
      return;
    }
  if (ct->kind == TK_MAP)
    {
      tree m = save_to_tmp (fc, coll.t);
      /* Like V: when the body deletes from the map, the loop goes over a
	 copy of it, made when the loop starts; otherwise it sees the
	 changes.  */
      if (s->expr && body_deletes_from (s->body, expr_to_string (s->expr)))
	m = save_to_tmp (fc, build_call_n (rt ("__v_map_clone"), 1, m));
      tree it_gt = v_int_type ();
      tree idx = fc.tmp (it_gt);
      tree kp = fc.tmp (ptr_type_node);
      tree vp = fc.tmp (ptr_type_node);
      fc.add (build2 (MODIFY_EXPR, it_gt, idx, build_int_cst (it_gt, 0)));
      for_loop_frame (fc, s, top, brk, cont);
      fc.add (label_stmt (top));
      tree next = build_call_n (rt ("__v_map_next"), 4, m, idx,
				build_fold_addr_expr (kp),
				build_fold_addr_expr (vp));
      fc.add (build2 (MODIFY_EXPR, it_gt, idx, next));
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (LT_EXPR, boolean_type_node, idx,
			      build_int_cst (it_gt, 0)),
		      goto_label (brk), build_empty_stmt (s->loc)));
      fc.push_scope ();
      VType *kt = ct->elem, *vt = ct->elem2;
      if (!s->key_var.empty () && s->key_var != "_")
	{
	  tree kv = build_simple_mem_ref (fold_convert
					  (build_pointer_type (gcc_type (kt)),
					   kp));
	  declare_local (fc, s->key_var, kt, kv, false,
			 loop_var (fc, s, true, kt));
	}
      /* As V's documentation has it, the values of a map that are
	 references or options stay of their type in `for v in &m`.  */
      bool kept = false;
      if (by_ref && (unalias (vt)->kind == TK_PTR
		     || unalias (vt)->kind == TK_OPTION))
	{
	  by_ref = false;
	  kept = true;
	}
      if (!s->val_var.empty () && s->val_var != "_")
	{
	  tree vpt = build_pointer_type (gcc_type (vt));
	  /* `for _, mut v in &m` of such values: a copy that may be changed,
	     as with the official compiler.  */
	  if (kept && s->val_mut)
	    declare_local (fc, s->val_var, vt,
			   build_simple_mem_ref (fold_convert (vpt, vp)),
			   true, loop_var (fc, s, false, vt));
	  else if (s->val_mut || by_ref)
	    {
	      tree p = fc.make_var (vpt, s->val_var.c_str ());
	      fc.add (build2 (MODIFY_EXPR, vpt, p, fold_convert (vpt, vp)));
	      if (by_ref)
		fc.declare (s->val_var, ptr_to (vt), p, s->val_mut,
			    loop_var (fc, s, false, ptr_to (vt)))
		  ->auto_deref = s->val_mut;
	      else
		{
		  LocalVar *lv = fc.declare (s->val_var, vt, p, true,
					     loop_var (fc, s, false, vt));
		  lv->is_ref = true;
		  lv->is_mut_param = true;
		}
	    }
	  else
	    declare_local (fc, s->val_var, vt,
			   build_simple_mem_ref (fold_convert (vpt, vp)),
			   false, loop_var (fc, s, false, vt));
	}
      fc.add (lower_block (fc, s->body, true));
      fc.pop_scope ();
      fc.add (label_stmt (cont));
      fc.add (goto_label (top));
      fc.add (label_stmt (brk));
      fc.loops.pop_back ();
      fc.pop_scope ();
      return;
    }
  /* Custom iterators: a type with a `next() ?T` method, an interface
     that declares one included.  */
  FnInfo *next = own_next (coll.type);
  const IfaceMethod *inext = nullptr;
  if (!next && ct->kind == TK_IFACE)
    {
      resolve_iface (ct);
      for (auto &m : ct->iface->methods)
	if (m.name == "next" && m.params.empty () && m.ret
	    && unalias (m.ret)->kind == TK_OPTION)
	  inext = &m;
    }
  if (next || inext)
    {
      VType *nret = inext ? unalias (inext->ret) : nullptr;
      if (next)
	{
	  resolve_fn (next);
	  nret = next->ret;
	}
      if (nret->kind != TK_OPTION)
	{
	  error_at (it->loc, "the %<next%> method of %qs must return an "
			     "option", coll.type->name.c_str ());
	  fc.pop_scope ();
	  return;
	}
      /* Iterate over a mutable copy.  */
      tree iter = fc.tmp (gcc_type (coll.type));
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (iter), iter, coll.t));
      Value iv (iter, coll.type);
      iv.lvalue = true;
      iv.is_mut = true;
      tree idx = NULL_TREE;
      tree it_gt = v_int_type ();
      if (!s->key_var.empty ())
	{
	  idx = fc.tmp (it_gt);
	  fc.add (build2 (MODIFY_EXPR, it_gt, idx, build_int_cst (it_gt, 0)));
	}
      for_loop_frame (fc, s, top, brk, cont);
      fc.add (label_stmt (top));
      Value r = next ? call_method_value (fc, next, iv, std::vector<Value> (),
					  it->loc)
		     : call_iface_method (fc, iv, "next", std::vector<Value> (),
					  it->loc);
      if (!r.ok ())
	{
	  fc.loops.pop_back ();
	  fc.pop_scope ();
	  return;
	}
      tree opt = save_to_tmp (fc, r.t);
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (NE_EXPR, boolean_type_node, opt_state (opt),
			      build_int_cst (unsigned_char_type_node, 0)),
		      goto_label (brk), build_empty_stmt (s->loc)));
      fc.push_scope ();
      if (idx && s->key_var != "_")
	declare_local (fc, s->key_var, bt.int_, idx, false,
		       loop_var (fc, s, true, bt.int_));
      if (!s->val_var.empty () && s->val_var != "_")
	declare_local (fc, s->val_var, nret->elem, opt_data (opt),
		       s->val_mut, loop_var (fc, s, false, nret->elem));
      fc.add (lower_block (fc, s->body, true));
      fc.pop_scope ();
      fc.add (label_stmt (cont));
      if (idx)
	fc.add (build2 (MODIFY_EXPR, it_gt, idx,
			build2 (PLUS_EXPR, it_gt, idx,
				build_int_cst (it_gt, 1))));
      fc.add (goto_label (top));
      fc.add (label_stmt (brk));
      fc.loops.pop_back ();
      fc.pop_scope ();
      return;
    }
  error_at (it->loc, "cannot iterate over a value of type %qs",
	    coll.type->name.c_str ());
  fc.pop_scope ();
}

/* ---------------------------------------------------------------------
   Constants and globals.  */

tree
global_var_decl (const std::string &symbol, tree type, bool external)
{
  tree v = build_decl (UNKNOWN_LOCATION, VAR_DECL,
		       get_identifier (symbol.c_str ()), type);
  TREE_PUBLIC (v) = 1;
  TREE_STATIC (v) = !external;
  DECL_EXTERNAL (v) = external;
  TREE_USED (v) = 1;
  DECL_CONTEXT (v) = translation_unit_decl ();
  if (type != error_mark_node && COMPLETE_TYPE_P (type))
    align_decl (v);
  if (!external)
    add_global_decl (v);
  return v;
}

tree
mutable_global (const std::string &name, tree type)
{
  return global_var_decl (name, type, false);
}

/* Declare the variable of the constant C of type T.  */

static tree
declare_const_var (ConstInfo *c, VType *t)
{
  std::string sym = (c->mod->cprefix.empty () ? std::string ("")
		     : c->mod->cprefix + "__")
		    + symbol_part (c->decl->name);
  /* As V's documentation has it, `const value = value()` may name a function of
     the constant's name; as with the official compiler, such a constant is
     _const_mod__name.  */
  if (c->mod->fns.count (c->decl->name))
    sym = "_const_" + sym;
  return global_var_decl (sym, gcc_type (t), !c->mod->is_current);
}

ConstInfo *
own_constant (FnCtx &fc, Expr *x)
{
  x = strip_parens (x);
  while (x && (x->kind == E_INDEX || x->kind == E_SELECTOR) && x->a)
    x = strip_parens (x->a);
  if (!x || x->kind != E_IDENT || fc.lookup_var (x->name))
    return nullptr;
  ConstInfo *c = find_const (fc.mod, x->name);
  if (!c || !c->resolving || !c->decl || !c->decl->value)
    return nullptr;
  if (c->own_type)
    return c;
  /* A struct, or a fixed array of them.  */
  Expr *v = strip_parens (c->decl->value);
  Expr *el = v->kind == E_ARRAY_LIT && v->flag && !v->args.empty ()
	     ? strip_parens (v->args[0]) : v;
  if (el->kind != E_STRUCT_INIT || !el->type)
    return nullptr;
  VType *t = fc.resolve (el->type);
  if (is_error (t) || unalias (t)->kind != TK_STRUCT
      || unalias (t)->is_generic_template)
    return nullptr;
  c->own_type = el == v ? t : fixed_of (t, v->args.size ());
  c->var = declare_const_var (c, c->own_type);
  return c;
}

void
resolve_const (ConstInfo *c)
{
  c->used = true;
  if (c->resolved)
    return;
  if (c->resolving)
    {
      c->type = bt.err;
      /* One whose type is only looked for goes on being resolved.  */
      if (global_dc->get_diagnostic_buffer ())
	return;
      error_at (c->decl->loc, "constant %qs depends on itself",
		c->decl->name.c_str ());
      c->resolved = true;
      return;
    }
  c->resolving = true;
  FnCtx fc;
  fc.in_init = true;
  fc.mod = c->mod;
  fc.file = c->decl->file;
  fc.discard = true;
  fc.push_scope ();
  fc.push_stmts ();
  InitHeapLocals heap (c->decl->value, c->mod, c->decl->file);
  fc.init_tail = init_tail (c->decl->value);
  Value v = lower_expr (fc, c->decl->value);
  tree st = fc.pop_stmts ();
  /* A constant declared with an untyped integer or float literal
     expression keeps behaving like a literal, as V's documentation says
     (`const bias = 1023` compares with a u64 and assigns to an f32).  */
  if (v.ok () && (v.type->kind == TK_INT_LIT || v.type->kind == TK_FLOAT_LIT)
      && tsi_end_p (tsi_start (st))
      && (TREE_CODE (v.t) == INTEGER_CST || TREE_CODE (v.t) == REAL_CST))
    {
      c->type = v.type;
      c->folded = v.t;
      c->resolving = false;
      c->resolved = true;
      return;
    }
  v = default_literal (v);
  if (v.ok () && unalias (v.type)->kind == TK_TUPLE)
    {
      error_at (c->decl->loc, "const declarations do not support multiple "
		"return values");
      v = error_value ();
    }
  c->type = v.ok () ? v.type : bt.err;
  if (v.ok ())
    {
      bool simple = tsi_end_p (tsi_start (st));
      tree t = v.t;
      bool is_const = simple && (TREE_CODE (t) == INTEGER_CST
				 || TREE_CODE (t) == REAL_CST
				 || (TREE_CODE (t) == CONSTRUCTOR
				     && TREE_CONSTANT (t)
				     && unalias (v.type)->kind == TK_STRING));
      if (is_const)
	c->folded = t;
      else
	{
	  if (!c->own_type)
	    c->var = declare_const_var (c, c->type);
	  else if (unalias (c->own_type) != unalias (c->type))
	    {
	      error_at (c->decl->loc, "constant %qs depends on itself",
			c->decl->name.c_str ());
	      c->type = bt.err;
	      c->resolving = false;
	      c->resolved = true;
	      return;
	    }
	  /* A constant whose value is constant data, such as a fixed array
	     or a struct, has it statically, in read-only memory; any other
	     one gets it at run time, from the initialization of its
	     module.  */
	  c->is_static = (simple && !TREE_SIDE_EFFECTS (t)
			  && initializer_constant_valid_p
			       (t, TREE_TYPE (c->var)) != NULL_TREE);
	  if (c->is_static)
	    {
	      if (c->mod->is_current)
		DECL_INITIAL (c->var) = t;
	      TREE_READONLY (c->var) = 1;
	    }
	  else
	    {
	      TREE_READONLY (c->var) = 0;
	      c->needs_init = c->mod->is_current;
	    }
	}
    }
  c->resolving = false;
  c->resolved = true;
}

static void
resolve_global (GlobalInfo *g)
{
  if (g->resolved)
    return;
  g->resolved = true;
  GlobalDecl *gd = g->decl;
  TypeCtx ctx;
  ctx.mod = g->mod;
  ctx.file = gd->file;
  if (gd->type)
    g->type = resolve_type (gd->type, ctx);
  else if (gd->value)
    {
      FnCtx fc;
      fc.in_init = true;
      fc.mod = g->mod;
      fc.file = gd->file;
      fc.discard = true;
      fc.push_scope ();
      fc.push_stmts ();
      InitHeapLocals heap (gd->value, g->mod, gd->file);
      fc.init_tail = init_tail (gd->value);
      Value v = default_literal (lower_expr (fc, gd->value));
      fc.pop_stmts ();
      g->type = v.ok () ? v.type : bt.err;
      /* A global initialized with nil is a voidptr.  */
      if (g->type->kind == TK_NIL)
	g->type = bt.voidptr;
    }
  else
    g->type = bt.err;
  if (!g->is_c_extern && unknown_c_layout (g->type, gd->loc))
    g->type = bt.err;
  if (is_error (g->type))
    return;
  if (g->type->kind == TK_SHARED)
    g->is_shared = true;
  std::string sym;
  const Attr *exp = find_attr (gd->attrs, "export");
  if (g->is_c_extern)
    sym = gd->name;
  else if (exp)
    {
      sym = exp->arg;
      if (g->mod->is_current)
	check_export_name (sym, gd->loc);
    }
  else
    sym = (g->mod->cprefix.empty () ? std::string ("")
	   : g->mod->cprefix + "__") + symbol_part (gd->name);
  bool external = g->is_c_extern || !g->mod->is_current;
  g->var = global_var_decl (sym, gcc_type (g->type), external);
  if (find_attr (gd->attrs, "weak"))
    DECL_WEAK (g->var) = 1;
  if (gd->is_volatile)
    mark_volatile_decl (g->var, g->type);
  /* `name atomic T`.  */
  if (gd->type && gd->type->kind == TR_ATOMIC)
    {
      if (atomic_type_ok (g->type))
	mark_atomic_decl (g->var, false);
      else
	stricter_rule (gd->loc, Upstream::none,
		       "an atomic value is a number, a %<bool%>, an %<enum%>, "
		       "a pointer or a function of at most 8 bytes");
    }
  if (!external)
    if (const Attr *sec = find_attr (gd->attrs, "_linker_section"))
      {
	if (!gd->value || strip_parens (gd->value)->kind != E_UNSAFE)
	  check_section_name (sec->arg, false, gd->loc);
	set_decl_section_name (g->var, sec->arg.c_str ());
      }
  if (gd->is_const)
    TREE_READONLY (g->var) = 1;
}

GlobalInfo *
find_global (Module *m, const std::string &name)
{
  auto it = m->globals.find (name);
  if (it == m->globals.end ())
    return nullptr;
  resolve_global (it->second);
  return it->second;
}

tree
global_value (GlobalInfo *g)
{
  resolve_global (g);
  return g->var;
}

/* Whether a global of type T, a fixed array or a sum, starts out with the
   defaults of what it holds, as variables do.  The official compiler leaves
   them zero, so that its programs crash where they lock a shared field.  */

static bool
global_elem_defaults (VType *t)
{
  if (!t || (t->kind != TK_FIXED && t->kind != TK_SUM)
      || !type_has_defaults (t))
    return false;
  if (!flag_v_issue_compatible)
    return true;
  while (t->kind == TK_FIXED)
    t = unalias (t->elem);
  std::string field;
  const char *kind;
  return zero_struct_null_field (t, &field, &kind, true)
	 && !strcmp (kind, "shared");
}

/* Lower in FC, into *OUT, the value that initializes the global G: its
   initializer, or without one, the defaults of its fields if it is a
   struct, as T{} has them, or else its zero value.  Return false if G
   starts out as all zero bits, which needs no initialization.  */

static bool
global_initial_value (FnCtx &fc, GlobalInfo *g, Value *out)
{
  GlobalDecl *gd = g->decl;
  VType *ugt = unalias (g->type);
  if (gd->value
      || (ugt && ugt->kind == TK_STRUCT && !ugt->is_c && ugt->st
	  && !ugt->st->is_noinit)
      || (ugt && ugt->kind == TK_CHAN && ugt->elem)
      || global_elem_defaults (ugt))
    {
      Value v;
      if (gd->value)
	{
	  InitHeapLocals heap (gd->value, g->mod, gd->file);
	  Expr *saved = fc.init_tail;
	  fc.init_tail = init_tail (gd->value);
	  v = lower_expr (fc, gd->value, g->type);
	  fc.init_tail = saved;
	}
      else if (ugt->kind == TK_CHAN)
	/* An unbuffered channel, as with the official compiler, as for a
	   field.  */
	v = Value (build_call_n (rt ("__v_chan_new"), 2,
				 elem_size_tree (ugt->elem), isize_cst (0)),
		   g->type);
      else if (ugt->kind != TK_STRUCT)
	v = default_value (fc, g->type, gd->loc);
      else
	{
	  Expr fake;
	  fake.kind = E_STRUCT_INIT;
	  fake.loc = gd->loc;
	  bool saved = fc.implicit_zero;
	  fc.implicit_zero = true;
	  v = lower_struct_init (fc, &fake, g->type);
	  fc.implicit_zero = saved;
	}
      *out = convert_to (fc, v, g->type, gd->loc);
      return true;
    }
  Value z = zero_val (g->type);
  if (!z.ok ()
      || (TREE_CODE (z.t) == CONSTRUCTOR && CONSTRUCTOR_NELTS (z.t) == 0)
      || integer_zerop (z.t))
    return false;
  *out = z;
  return true;
}

/* Whether the value V, which initializes the variable VAR, is constant
   data that VAR can have statically.  */

static bool
static_initializer_p (const Value &v, tree var)
{
  return v.ok () && !TREE_SIDE_EFFECTS (v.t)
	 && initializer_constant_valid_p (v.t, TREE_TYPE (var)) != NULL_TREE;
}

/* Whether the initialization of its module sets the initial value of the
   global G at run time, rather than G having it statically.  */

static bool
global_run_time_init (GlobalInfo *g)
{
  resolve_global (g);
  if (g->run_time_init >= 0)
    return g->run_time_init;
  bool rti;
  if (g->is_c_extern || !g->var)
    rti = false;
  else if (g->is_shared)
    rti = true;
  else
    {
      FnCtx fc;
      fc.in_init = true;
      fc.mod = g->mod;
      fc.file = g->decl->file;
      fc.discard = true;
      fc.push_scope ();
      fc.push_stmts ();
      Value v;
      bool init = global_initial_value (fc, g, &v);
      tree st = fc.pop_stmts ();
      rti = init && !(tsi_end_p (tsi_start (st))
		      && static_initializer_p (v, g->var));
    }
  g->run_time_init = rti;
  return rti;
}

/* The names that the initializer of a constant, or a function, refers to,
   in the order in which it does: those of constants, functions and methods,
   and, after a `struct ', those of the structs that it makes values of,
   whose fields have defaults.  */

struct ReferencedNames
{
  std::vector<std::string> order;
  std::set<std::string> seen;

  void add (const std::string &n)
  {
    if (!n.empty () && seen.insert (n).second)
      order.push_back (n);
  }
  void type (TypeRef *t);
  void expr (Expr *e);
  void stmt (Stmt *s);
  void block (Block *b);
};

void
ReferencedNames::type (TypeRef *t)
{
  for (; t; t = t->elem)
    {
      if (t->kind == TR_NAME && t->mod.empty ())
	add ("struct " + t->name);
      for (TypeRef *a : t->args)
	type (a);
      type (t->elem2);
    }
}

void
ReferencedNames::expr (Expr *e)
{
  if (!e)
    return;
  /* Also of a constant qualified with its module's name, `mod.name`, and
     of a method.  */
  if (e->kind == E_IDENT || e->kind == E_SELECTOR)
    add (e->name);
  else if (e->kind == E_INFIX)
    /* The method that overloads it.  */
    add (tok_kind_name (e->op));
  else if (e->kind == E_INTERP)
    add ("str");
  type (e->type);
  for (TypeRef *t : e->targs)
    type (t);
  expr (e->a);
  expr (e->b);
  expr (e->c);
  for (Expr *x : e->args)
    expr (x);
  for (Expr *x : e->rargs)
    expr (x);
  for (auto &br : e->ifs)
    {
      expr (br.cond);
      block (br.body);
    }
  for (auto &br : e->matches)
    {
      for (Expr *p : br.patterns)
	expr (p);
      block (br.body);
    }
  for (auto &br : e->selects)
    {
      stmt (br.stmt);
      expr (br.timeout);
      block (br.body);
    }
  block (e->block);
  if (e->fn)
    block (e->fn->body);
}

void
ReferencedNames::stmt (Stmt *s)
{
  if (!s)
    return;
  for (Expr *x : s->lhs)
    expr (x);
  for (Expr *x : s->rhs)
    expr (x);
  expr (s->expr);
  expr (s->msg);
  if (s->kind == S_FOR_IN)
    add ("next");
  stmt (s->init);
  stmt (s->post);
  block (s->body);
  stmt (s->else_stmt);
}

void
ReferencedNames::block (Block *b)
{
  if (b)
    for (Stmt *s : b->stmts)
      stmt (s);
}

/* Initialize the global G in FC, which lowers the initialization of its
   module.  */

static void
init_global (FnCtx &fc, GlobalInfo *g)
{
  GlobalDecl *gd = g->decl;
  fc.file = gd->file;
  if (!gd->value && !translated_code (fc))
    {
      /* As reference fields must be set in struct literals, a global
	 that would start out as a null reference, function or
	 interface needs an initializer, which the official V
	 compiler does not require.  */
      VType *ug = unalias (g->type);
      bool array = ug->kind == TK_FIXED;
      while (ug->kind == TK_FIXED)
	ug = unalias (ug->elem);
      std::string field, tn = type_name (g->type);
      const char *kind = null_zero_kind (ug);
      if (kind && !g->is_shared && !array)
	{
	  if (stricter_rule (gd->loc, Upstream::none,
			     "the %s global %qs needs an initializer, "
			     "%<unsafe { nil }%> for a null one", kind,
			     gd->name.c_str ()))
	    return;
	}
      else if (kind && !g->is_shared)
	{
	  if (stricter_rule (gd->loc, Upstream::none,
			     "global %qs needs an initializer: its %s "
			     "elements would be null; %<unsafe { "
			     "%s{} }%> keeps them null",
			     gd->name.c_str (), kind, tn.c_str ()))
	    return;
	}
      else if (!zero_struct_null_field (ug, &field, &kind)
	       && (kind = null_in_zero (ug->kind == TK_SHARED
					? ug->elem : ug, &field,
					false)))
	{
	  if (stricter_rule (gd->loc, Upstream::none,
			     "global %qs needs an initializer: its zero "
			     "value holds a null %s",
			     gd->name.c_str (), kind))
	    return;
	}
      else if (zero_struct_null_field (ug, &field, &kind))
	{
	  if (stricter_rule (gd->loc, Upstream::none,
			     "global %qs needs an initializer: its %s "
			     "field %qs would be null; initialize the "
			     "field, with %<unsafe { nil }%> for a null "
			     "one", gd->name.c_str (), kind,
			     field.c_str ()))
	    return;
	}
    }
  if (g->is_shared)
    {
      /* Allocate the shared block.  */
      tree pt = TREE_TYPE (g->var);
      tree blk_t = TREE_TYPE (pt);
      fc.add (build2 (MODIFY_EXPR, pt, g->var,
		      fold_convert (pt, build_alloc
				    (TYPE_SIZE_UNIT (blk_t)))));
      tree mf = TYPE_FIELDS (blk_t);
      fc.add (build2 (MODIFY_EXPR, ptr_type_node,
		      build3 (COMPONENT_REF, ptr_type_node,
			      build_simple_mem_ref (g->var), mf,
			      NULL_TREE),
		      build_call_n (rt ("__v_mutex_new"), 0)));
      /* The value starts out as the default of its type, as with
	 the official compiler: the first value of an enum, also as
	 the elements of a fixed array, a struct with its field
	 defaults.  */
      VType *inner = unalias (g->type)->elem;
      Value iv = default_value (fc, inner, gd->loc);
      if (iv.ok ()
	  && !(TREE_CODE (iv.t) == CONSTRUCTOR
	       && CONSTRUCTOR_NELTS (iv.t) == 0)
	  && !initializer_zerop (iv.t))
	{
	  tree vf = DECL_CHAIN (mf);
	  iv = convert_to (fc, iv, inner, gd->loc);
	  if (iv.ok ())
	    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (vf),
			    build3 (COMPONENT_REF, TREE_TYPE (vf),
				    build_simple_mem_ref (g->var), vf,
				    NULL_TREE),
			    fold_convert (TREE_TYPE (vf), iv.t)));
	}
      return;
    }
  Value v;
  if (!global_initial_value (fc, g, &v) || !v.ok ())
    return;
  /* Numeric, null and constant aggregate initializers are static,
     so that code that runs before the module is initialized, such
     as a kernel's early code (see @[before_vinit]), and the loader of
     the program, which reads requests stored in a linker section,
     can use them; the initialization of the module then keeps what
     that code changed.  */
  if (static_initializer_p (v, g->var))
    {
      DECL_INITIAL (g->var) = v.t;
      return;
    }
  if (find_attr (gd->attrs, "cinit"))
    error_at (gd->loc, "the initializer of %<@[cinit]%> global %qs "
	      "is not constant", gd->name.c_str ());
  /* What a linker section holds is read from the image of the
     program, by the loader for example, before it runs.  The
     official V compiler initializes it as any other global.  */
  else if (const Attr *sec = find_attr (gd->attrs, "_linker_section"))
    stricter_rule (gd->loc, Upstream::none, "the initializer of global "
		   "%qs, which %<@[_linker_section]%> puts in %qs, is "
		   "not constant", gd->name.c_str (),
		   sec->arg.c_str ());
  /* One that is constant is in memory that nothing writes.  */
  else if (gd->is_const)
    {
      error_at (gd->loc, "const global %qs must be initialized with a "
		"constant expression", gd->name.c_str ());
      return;
    }
  /* @[before_vinit] code was told that the global is static.  */
  if (g->run_time_init == 0)
    internal_error ("global %qs was taken to be initialized "
		    "statically", gd->name.c_str ());
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (g->var), g->var, v.t));
}

/* The order in which the constants of a module are initialized, and then its
   globals: that of their declarations, but those that the initializer of one
   needs, itself or in the functions of the module that it calls, go before
   it.  The official compiler has no such order for globals, so that a
   function that an initializer calls may read zeros in them.  */

class ConstOrder
{
public:
  ConstOrder (Module *m);
  /* Initialize C or G, and before it what it needs.  */
  void init (FnCtx &fc, ConstInfo *c);
  void init (FnCtx &fc, GlobalInfo *g);

private:
  Module *mod;
  std::map<std::string, std::vector<FnDecl *> > fns;
  std::map<std::string, StructDecl *> structs;
  std::map<Decl *, ReferencedNames> refs;
  std::set<ConstInfo *> done;
  std::set<ConstInfo *> active;
  std::set<GlobalInfo *> done_globals;
  std::set<GlobalInfo *> active_globals;

  std::vector<std::string> reached (ReferencedNames all);
  void init_globals (FnCtx &fc, const std::vector<std::string> &names,
		     location_t loc, const std::string &what);
  std::vector<ConstInfo *> direct (ConstInfo *c);
  std::vector<ConstInfo *> through_calls (ConstInfo *c);
  bool needs_active (ConstInfo *c, std::set<ConstInfo *> &seen);
};

ConstOrder::ConstOrder (Module *m) : mod (m)
{
  for (auto *fu : m->files)
    for (auto *d : fu->decls)
      if (d->kind == D_FN)
	fns[d->name].push_back (static_cast<FnDecl *> (d));
      else if (d->kind == D_STRUCT)
	structs[d->name] = static_cast<StructDecl *> (d);
}

/* The constants of the module that the initializer of C names.  */

std::vector<ConstInfo *>
ConstOrder::direct (ConstInfo *c)
{
  ReferencedNames r;
  r.expr (c->decl->value);
  std::vector<ConstInfo *> out;
  for (auto &n : r.order)
    {
      ConstInfo *d = find_const (mod, n);
      if (d && d != c && d->mod == mod && d->decl)
	out.push_back (d);
    }
  return out;
}

/* The names ALL, and those that the functions of these names, and the
   defaults of the structs of these names, use in turn.  */

std::vector<std::string>
ConstOrder::reached (ReferencedNames all)
{
  for (size_t i = 0; i < all.order.size (); i++)
    {
      std::string n = all.order[i];
      std::vector<Decl *> decls;
      if (n.compare (0, 7, "struct ") == 0)
	{
	  auto it = structs.find (n.substr (7));
	  if (it != structs.end ())
	    decls.push_back (it->second);
	}
      else
	{
	  auto it = fns.find (n);
	  if (it != fns.end ())
	    decls.insert (decls.end (), it->second.begin (),
			  it->second.end ());
	}
      for (Decl *d : decls)
	{
	  auto known = refs.find (d);
	  if (known == refs.end ())
	    {
	      ReferencedNames r;
	      if (d->kind == D_FN)
		r.block (static_cast<FnDecl *> (d)->body);
	      else
		for (auto &f : static_cast<StructDecl *> (d)->fields)
		  if (f.def)
		    r.expr (f.def);
		  else
		    r.type (f.type);
	      known = refs.emplace (d, r).first;
	    }
	  for (auto &x : known->second.order)
	    all.add (x);
	}
    }
  return all.order;
}

/* Those that the functions that it may call, and the defaults of the
   structs that it makes, name.  */

std::vector<ConstInfo *>
ConstOrder::through_calls (ConstInfo *c)
{
  ReferencedNames all;
  all.expr (c->decl->value);
  std::vector<ConstInfo *> out;
  std::set<ConstInfo *> found;
  for (auto &n : reached (all))
    if (!all.seen.count (n))
      {
	ConstInfo *d = find_const (mod, n);
	if (d && d != c && d->mod == mod && d->decl
	    && found.insert (d).second)
	  out.push_back (d);
      }
  return out;
}

/* Initialize the globals of NAMES, which the initializer of WHAT, at LOC,
   may read, before it.  Refuse one whose own initializer needs WHAT, so that
   it is still zero then, if that is a null reference.  */

void
ConstOrder::init_globals (FnCtx &fc, const std::vector<std::string> &names,
			  location_t loc, const std::string &what)
{
  if (flag_v_issue_compatible)
    return;
  for (auto &n : names)
    if (GlobalInfo *g = find_global (mod, n))
      {
	if (g->mod != mod)
	  continue;
	std::string field;
	const char *kind;
	if (active_globals.count (g) && g->decl && g->decl->name != what
	    && (kind = null_in_zero (g->type, &field, true)))
	  stricter_rule (loc, Upstream::none, "the initializers of %qs and of "
			 "the global %qs need each other, so that one of them "
			 "reads a null %s", what.c_str (),
			 g->decl->name.c_str (), kind);
	else
	  init (fc, g);
      }
}

void
ConstOrder::init (FnCtx &fc, GlobalInfo *g)
{
  if (!g->decl || g->is_c_extern || !g->var || !done_globals.insert (g).second)
    return;
  active_globals.insert (g);
  ReferencedNames all;
  if (g->decl->value)
    all.expr (g->decl->value);
  else
    all.type (g->decl->type);
  std::vector<std::string> names = reached (all);
  if (!flag_v_issue_compatible)
    for (auto &n : names)
      {
	ConstInfo *d = find_const (mod, n);
	if (d && d->mod == mod && d->decl)
	  init (fc, d);
      }
  init_globals (fc, names, g->decl->loc, g->decl->name);
  active_globals.erase (g);
  FileUnit *saved_file = fc.file;
  init_global (fc, g);
  fc.file = saved_file;
}

/* Whether C needs a constant whose initialization waits for others.  */

bool
ConstOrder::needs_active (ConstInfo *c, std::set<ConstInfo *> &seen)
{
  if (active.count (c))
    return true;
  if (done.count (c) || !seen.insert (c).second)
    return false;
  for (ConstInfo *d : direct (c))
    if (needs_active (d, seen))
      return true;
  for (ConstInfo *d : through_calls (c))
    if (needs_active (d, seen))
      return true;
  return false;
}

void
ConstOrder::init (FnCtx &fc, ConstInfo *c)
{
  if (!done.insert (c).second)
    return;
  resolve_const (c);
  if (!c->needs_init)
    {
      /* The value of one that is constant data was only looked at, without
	 the checks of code that runs.  */
      if (c->is_static && c->mod->is_current)
	{
	  FileUnit *saved_file = fc.file;
	  fc.file = c->decl->file;
	  fc.push_stmts ();
	  fc.push_scope ();
	  InitHeapLocals heap (c->decl->value, c->mod, c->decl->file);
	  Expr *saved_tail = fc.init_tail;
	  fc.init_tail = init_tail (c->decl->value);
	  fc.check_only = true;
	  lower_expr (fc, c->decl->value, c->type);
	  fc.check_only = false;
	  fc.init_tail = saved_tail;
	  fc.pop_scope ();
	  fc.pop_stmts ();
	  fc.file = saved_file;
	}
      return;
    }
  active.insert (c);
  for (ConstInfo *d : direct (c))
    init (fc, d);
  /* A function need not read every constant that it names: one that needs
     C itself waits for it.  */
  for (ConstInfo *d : through_calls (c))
    {
      std::set<ConstInfo *> seen;
      if (!done.count (d) && !needs_active (d, seen))
	init (fc, d);
    }
  if (!flag_v_issue_compatible)
    {
      ReferencedNames all;
      all.expr (c->decl->value);
      init_globals (fc, reached (all), c->decl->loc, c->decl->name);
    }
  active.erase (c);
  FileUnit *saved_file = fc.file;
  fc.file = c->decl->file;
  InitHeapLocals heap (c->decl->value, c->mod, c->decl->file);
  Expr *saved_tail = fc.init_tail;
  fc.init_tail = init_tail (c->decl->value);
  Value v = lower_expr (fc, c->decl->value, c->type);
  fc.init_tail = saved_tail;
  v = convert_to (fc, v, c->type, c->decl->loc);
  fc.file = saved_file;
  if (v.ok ())
    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (c->var), c->var, v.t));
}

/* The module initialization function: initializes the imported modules,
   the constants and globals that need run-time initialization, and calls
   the module's init().  */

static tree
module_init_decl (Module *m)
{
  if (m->init_decl)
    return m->init_decl;
  tree fntype = build_function_type_list (void_type_node, NULL_TREE);
  std::string name = m->cprefix + "____v_init";
  if (m->is_current)
    m->init_decl = new_function (name, fntype, false);
  else
    {
      tree d = build_decl (UNKNOWN_LOCATION, FUNCTION_DECL,
			   get_identifier (name.c_str ()), fntype);
      DECL_EXTERNAL (d) = 1;
      TREE_PUBLIC (d) = 1;
      DECL_CONTEXT (d) = translation_unit_decl ();
      m->init_decl = d;
    }
  return m->init_decl;
}

tree
build_module_init_call (Module *m)
{
  return build_call_n (module_init_decl (m), 0);
}

static void
emit_module_init (Module *m)
{
  tree fndecl = module_init_decl (m);
  std::vector<tree> tables;
  if (m == comp.current && (m->path == "main" || flag_v_test))
    tables = reflection_table_functions ();
  FnCtx fc;
  fc.in_init = true;
  fc.mod = m;
  fc.file = m->files.empty () ? nullptr : m->files[0];
  fc.fndecl = fndecl;
  fc.ret = bt.void_;
  current_function_decl = fndecl;
  allocate_struct_function (fndecl, false);
  fc.push_scope ();
  fc.push_stmts ();
  /* Run once.  */
  tree flag = build_decl (UNKNOWN_LOCATION, VAR_DECL,
			  get_identifier ("__v_init_done"), boolean_type_node);
  TREE_STATIC (flag) = 1;
  DECL_CONTEXT (flag) = fndecl;
  DECL_ARTIFICIAL (flag) = 1;
  TREE_USED (flag) = 1;
  fc.vars.push_back (flag);
  fc.add (build3 (COND_EXPR, void_type_node, flag,
		  build1 (RETURN_EXPR, void_type_node, NULL_TREE),
		  build_empty_stmt (UNKNOWN_LOCATION)));
  fc.add (build2 (MODIFY_EXPR, boolean_type_node, flag, boolean_true_node));
  for (auto *d : m->deps)
    if (d != m)
      fc.add (build_module_init_call (d));
  for (tree t : tables)
    fc.add (build_call_n (t, 0));
  ConstOrder order (m);
  /* A compile-time evaluation helper initializes only the constants that
     its code uses.  */
  bool helper = ctfe_child_mode ();
  for (auto *fu : m->files)
    for (auto *d : fu->decls)
      if (d->kind == D_CONST)
	{
	  ConstInfo *c = find_const (m, d->name);
	  if (c && (!helper || c->used))
	    order.init (fc, c);
	}
  for (auto *fu : m->files)
    for (auto *d : fu->decls)
      if (d->kind == D_GLOBAL)
	if (GlobalInfo *g = find_global (m, d->name))
	  order.init (fc, g);
  fc.file = m->files.empty () ? nullptr : m->files[0];
  /* Compile-time evaluation does not run the init() functions.  */
  if (m->has_init_fn && !helper && !flag_v_ctfe_dep)
    {
      FnInfo *f = m->fns["init"];
      fc.add (build_call_n (get_fn_decl (f), 0));
    }
  if (m->has_cleanup_fn)
    {
      FnInfo *f = m->fns["cleanup"];
      tree fd = get_fn_decl (f);
      fc.add (build_call_n (rt ("__v_register_cleanup"), 1,
			    build_fold_addr_expr (fd)));
    }
  tree body = fc.pop_stmts ();
  finish_function (fndecl, body, fc.vars);
}

void
lower_module_init (Module *m)
{
  emit_module_init (m);
}

/* The run-time initialization mode: the garbage collector, in bit 8,
   whether the program has debug information (for panic reports), and in
   bit 9, whether a growing array frees the storage that it leaves without
   a garbage collector, as with the official V compiler.  */

static int
rt_init_mode ()
{
  return flag_v_gc_mode | (debug_info_level > DINFO_LEVEL_NONE ? 0x100 : 0)
	 | (flag_v_issue_compatible ? 0x200 : 0);
}

/* _vinit_caller and _vcleanup_caller, which initialize and clean up the
   run time and the modules of the program for programs that start
   elsewhere than in a C main() (shared libraries, freestanding code).  */

static void
emit_init_callers (Module *m)
{
  tree vfn = build_function_type_list (void_type_node, NULL_TREE);
  tree ic = new_function ("_vinit_caller", vfn, false);
  DECL_WEAK (ic) = 1;
  current_function_decl = ic;
  allocate_struct_function (ic, false);
  tree ib = alloc_stmt_list ();
  append_to_statement_list_force
    (build_call_n (rt ("__v_rt_init"), 3, integer_zero_node,
		   null_pointer_node,
		   build_int_cst (integer_type_node, rt_init_mode ())), &ib);
  append_to_statement_list_force (build_module_init_call (m), &ib);
  std::vector<tree> v2;
  finish_function (ic, ib, v2);
  tree cc = new_function ("_vcleanup_caller", vfn, false);
  DECL_WEAK (cc) = 1;
  current_function_decl = cc;
  allocate_struct_function (cc, false);
  tree cb = alloc_stmt_list ();
  append_to_statement_list_force (build_call_n (rt ("__v_rt_cleanup"), 0),
				  &cb);
  std::vector<tree> v3;
  finish_function (cc, cb, v3);
}

/* The C entry point.  */

static void
emit_main (Module *m, FnInfo *vmain)
{
  tree argv_t = build_pointer_type (build_pointer_type (char_type_node));
  tree fntype = build_function_type_list (integer_type_node,
					  integer_type_node, argv_t,
					  NULL_TREE);
  bool freestanding = opts.freestanding;
  tree fndecl = new_function (freestanding && !flag_v_main ? "v_main"
			      : "main", fntype, false);
  tree pargc = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			   get_identifier ("argc"), integer_type_node);
  DECL_ARG_TYPE (pargc) = integer_type_node;
  DECL_CONTEXT (pargc) = fndecl;
  tree pargv = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			   get_identifier ("argv"), argv_t);
  DECL_ARG_TYPE (pargv) = argv_t;
  DECL_CONTEXT (pargv) = fndecl;
  DECL_CHAIN (pargc) = pargv;
  DECL_ARGUMENTS (fndecl) = pargc;
  current_function_decl = fndecl;
  allocate_struct_function (fndecl, false);
  std::vector<tree> vars;
  tree body = alloc_stmt_list ();
  append_to_statement_list_force
    (build_call_n (rt ("__v_rt_init"), 3, pargc,
		   fold_convert (ptr_type_node, pargv),
		   build_int_cst (integer_type_node, rt_init_mode ())), &body);
  append_to_statement_list_force (build_module_init_call (m), &body);
  if (vmain)
    append_to_statement_list_force (build_call_n (get_fn_decl (vmain), 0),
				    &body);
  append_to_statement_list_force (build_call_n (rt ("__v_rt_cleanup"), 0),
				  &body);
  tree res = DECL_RESULT (fndecl);
  append_to_statement_list_force
    (build1 (RETURN_EXPR, void_type_node,
	     build2 (MODIFY_EXPR, integer_type_node, res,
		     integer_zero_node)), &body);
  finish_function (fndecl, body, vars);
  emit_init_callers (m);
}

/* Test mode: a main that runs every test_ function.  */

static void
emit_test_main (Module *m)
{
  tree argv_t = build_pointer_type (build_pointer_type (char_type_node));
  tree fntype = build_function_type_list (integer_type_node,
					  integer_type_node, argv_t,
					  NULL_TREE);
  tree fndecl = new_function ("main", fntype, false);
  tree pargc = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			   get_identifier ("argc"), integer_type_node);
  DECL_ARG_TYPE (pargc) = integer_type_node;
  DECL_CONTEXT (pargc) = fndecl;
  tree pargv = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			   get_identifier ("argv"), argv_t);
  DECL_ARG_TYPE (pargv) = argv_t;
  DECL_CONTEXT (pargv) = fndecl;
  DECL_CHAIN (pargc) = pargv;
  DECL_ARGUMENTS (fndecl) = pargc;
  current_function_decl = fndecl;
  allocate_struct_function (fndecl, false);
  tree body = alloc_stmt_list ();
  append_to_statement_list_force
    (build_call_n (rt ("__v_rt_init"), 3, pargc,
		   fold_convert (ptr_type_node, pargv),
		   build_int_cst (integer_type_node,
				  flag_v_gc_mode
				  | (debug_info_level > DINFO_LEVEL_NONE
				     ? 0x100 : 0))), &body);
  append_to_statement_list_force (build_module_init_call (m), &body);
  std::vector<FnInfo *> tests;
  FnInfo *begin = nullptr, *end = nullptr;
  for (auto *f : m->all_fns)
    {
      if (!f->decl || f->decl->is_method || f->is_c || !f->decl->body)
	continue;
      if (f->name.compare (0, 5, "test_") == 0)
	tests.push_back (f);
      else if (f->name == "testsuite_begin")
	begin = f;
      else if (f->name == "testsuite_end")
	end = f;
    }
  if (begin)
    append_to_statement_list_force (build_call_n (get_fn_decl (begin), 0),
				    &body);
  for (auto *t : tests)
    {
      resolve_fn (t);
      tree call = build_call_n (get_fn_decl (t), 0);
      if (t->ret && (t->ret->kind == TK_RESULT || t->ret->kind == TK_OPTION))
	{
	  /* A test returning an error fails.  */
	  tree tmp = build_decl (UNKNOWN_LOCATION, VAR_DECL, NULL_TREE,
				 TREE_TYPE (call));
	  DECL_CONTEXT (tmp) = fndecl;
	  DECL_ARTIFICIAL (tmp) = 1;
	  std::vector<tree> dummy;
	  append_to_statement_list_force
	    (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, call), &body);
	  append_to_statement_list_force
	    (build3 (COND_EXPR, void_type_node,
		     build2 (NE_EXPR, boolean_type_node, opt_state (tmp),
			     build_int_cst (unsigned_char_type_node, 0)),
		     build_call_n (rt ("__v_panic"), 1,
				   build_v_string ("test " + t->name
						   + " returned an error")),
		     build_empty_stmt (UNKNOWN_LOCATION)), &body);
	  DECL_CHAIN (tmp) = NULL_TREE;
	  /* Declare it in the outer bind.  */
	  static std::vector<tree> extra;
	  extra.push_back (tmp);
	}
      else
	append_to_statement_list_force (call, &body);
    }
  if (end)
    append_to_statement_list_force (build_call_n (get_fn_decl (end), 0),
				    &body);
  append_to_statement_list_force (build_call_n (rt ("__v_rt_cleanup"), 0),
				  &body);
  tree res = DECL_RESULT (fndecl);
  append_to_statement_list_force
    (build1 (RETURN_EXPR, void_type_node,
	     build2 (MODIFY_EXPR, integer_type_node, res,
		     integer_zero_node)), &body);
  std::vector<tree> vars;
  /* Collect temporaries created above.  */
  for (tree_stmt_iterator i = tsi_start (body); !tsi_end_p (i); tsi_next (&i))
    {
      tree t = tsi_stmt (i);
      if (TREE_CODE (t) == MODIFY_EXPR && VAR_P (TREE_OPERAND (t, 0))
	  && DECL_ARTIFICIAL (TREE_OPERAND (t, 0))
	  && DECL_CONTEXT (TREE_OPERAND (t, 0)) == fndecl)
	vars.push_back (TREE_OPERAND (t, 0));
    }
  finish_function (fndecl, body, vars);
}

void
emit_pending ()
{
  while (true)
    {
      if (!comp.pending_bodies.empty ())
	{
	  FnInfo *f = comp.pending_bodies.back ();
	  comp.pending_bodies.pop_back ();
	  if (f->emit_body && !f->body_emitted)
	    emit_fn_body (f);
	  continue;
	}
      if (!jobs.empty ())
	{
	  std::function<void ()> j = jobs.back ();
	  jobs.pop_back ();
	  j ();
	  continue;
	}
      /* What may queue more.  */
      if (emit_boxed_iface_str ())
	continue;
      break;
    }
}

/* Synthesize `fn main` from top-level statements (script mode).  */

static void
make_script_main (Module *m)
{
  std::vector<Stmt *> script;
  FileUnit *where = nullptr;
  for (auto *fu : m->files)
    for (auto *s : fu->script)
      {
	script.push_back (s);
	if (!where)
	  where = fu;
      }
  if (script.empty ())
    return;
  bool have_main = false;
  for (auto *fu : m->files)
    for (auto *d : fu->decls)
      if (d->kind == D_FN && d->name == "main"
	  && !static_cast<FnDecl *> (d)->is_method)
	have_main = true;
  if (have_main)
    {
      error_at (script[0]->loc, "statements outside of functions are only "
				"allowed when there is no %<fn main%>");
      return;
    }
  if (m->path != "main")
    {
      error_at (script[0]->loc, "statements outside of functions are only "
				"allowed in the main module");
      return;
    }
  FnDecl *fd = new FnDecl ();
  fd->name = "main";
  fd->loc = script[0]->loc;
  fd->file = where;
  fd->mod = m;
  fd->body = new Block ();
  fd->body->stmts = script;
  where->decls.push_back (fd);
}

void
compile_files (unsigned n, const char **names)
{
  init_runtime_decls ();
  Module *m = start_compilation (n, names);
  if (!m || seen_error ())
    return;

  /* Compile-time evaluation: a helper program, or the requests of this
     module.  */
  ctfe_collect (m);
  if (seen_error ())
    return;
  if (ctfe_child_mode ())
    {
      ctfe_emit_child (m);
      return;
    }
  ctfe_run (m);
  if (!check_declarations (m))
    return;
  /* The values of every enum of the module, also of those that nothing
     uses, for what is wrong with them.  */
  for (auto *fu : m->files)
    for (auto *d : fu->decls)
      if (d->kind == D_ENUM)
	{
	  auto it = m->types.find (d->name);
	  if (it != m->types.end ())
	    resolve_enum (it->second);
	}

  check_exports ();
  check_declared_names (m);

  /* Lower every function with a body in this module.  */
  for (auto *f : m->all_fns)
    {
      if (f->is_generic || !f->decl || !f->decl->body || f->is_c)
	continue;
      if (f->recv && f->recv->is_generic_template)
	continue;
      f->emit_body = true;
      get_fn_decl (f);
    }
  emit_pending ();

  /* Constants and globals of this module.  */
  for (auto &kv : m->consts)
    resolve_const (kv.second);
  for (auto &kv : m->globals)
    resolve_global (kv.second);

  emit_module_init (m);
  emit_pending ();

  /* A test file is a program of its own, also an internal test of
     another module than main, which declares that module.  */
  if (flag_v_test && m == comp.current)
    emit_test_main (m);
  else if (m->path == "main")
    {
      FnInfo *vmain = m->fns.count ("main") ? m->fns["main"] : nullptr;
      if (flag_v_test)
	emit_test_main (m);
      else if (vmain && flag_v_main)
	emit_main (m, vmain);
      else if (vmain && opts.freestanding)
	emit_main (m, vmain);
      else if (!vmain && flag_v_main && !opts.freestanding)
	/* A program without `fn main` and without top level statements
	   does nothing (V's implicit main).  */
	emit_main (m, nullptr);
      else if (!vmain)
	/* A program that starts elsewhere, such as a kernel.  */
	emit_init_callers (m);
    }
  emit_pending ();
  report_silent_failure ();
}

Module *setup_script (Module *m);

Module *
setup_script (Module *m)
{
  make_script_main (m);
  return m;
}

/* The day number of the date Y-M-D, and the date of a day number (Howard
   Hinnant's algorithms for the proleptic Gregorian calendar).  */

static long
days_from_civil (long y, unsigned m, unsigned d)
{
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned) (y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long) doe - 719468;
}

static std::string
civil_from_days (long z)
{
  z += 719468;
  long era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned) (z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long y = (long) yoe + era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  unsigned d = doy - (153 * mp + 2) / 5 + 1;
  unsigned m = mp < 10 ? mp + 3 : mp - 9;
  y += m <= 2;
  char buf[32];
  snprintf (buf, sizeof buf, "%04ld-%02u-%02u", y, m, d);
  return buf;
}

/* As the official V compiler does, report a use of a declaration that
   @[deprecated] marks: with a warning, or without a date, an error once
   the date of @[deprecated_after] has come, and a note before it.  KIND
   and NAME say what the declaration is.  */

void
report_deprecation (location_t loc, const char *kind, const std::string &name,
		    const Attrs &attrs)
{
  const Attr *dep = find_attr (attrs, "deprecated");
  if (!dep)
    return;
  std::string msg, after;
  auto m = dep->named.find ("msg");
  if (m != dep->named.end ())
    msg = m->second;
  else if (dep->has_arg && dep->named.empty ())
    msg = dep->arg;
  auto a = dep->named.find ("after");
  if (a != dep->named.end ())
    after = a->second;
  if (const Attr *da = find_attr (attrs, "deprecated_after"))
    after = da->arg;
  std::string custom = msg.empty () ? "" : "; " + msg;
  if (after.empty ())
    {
      warning_at (loc, OPT_Wdeprecated_declarations,
		  "%s %qs has been deprecated%s", kind, name.c_str (),
		  custom.c_str ());
      return;
    }
  time_t now = build_time ();
  struct tm tm;
  gmtime_r (&now, &tm);
  char today[32];
  snprintf (today, sizeof today, "%04d-%02d-%02d", tm.tm_year + 1900,
	    tm.tm_mon + 1, tm.tm_mday);
  if (after <= today)
    {
      error_at (loc, "%s %qs has been deprecated since %s%s", kind,
		name.c_str (), after.c_str (), custom.c_str ());
      return;
    }
  long y;
  unsigned mo, d;
  if (sscanf (after.c_str (), "%ld-%u-%u", &y, &mo, &d) != 3)
    return;
  std::string error_after = civil_from_days (days_from_civil (y, mo, d)
					     + 180);
  inform (loc, "%s %qs will be deprecated after %s, and will become an "
	  "error after %s%s", kind, name.c_str (), after.c_str (),
	  error_after.c_str (), custom.c_str ());
}

/* As the official V compiler does, warn about @[deprecated_after] without
   @[deprecated].  */

void
check_deprecation_attrs (const Attrs &attrs)
{
  const Attr *da = find_attr (attrs, "deprecated_after");
  if (da && !find_attr (attrs, "deprecated"))
    warning_at (da->loc, OPT_Wdeprecated_declarations,
		"%<@[deprecated_after]%> is only valid, in the presence of a "
		"%<@[deprecated]%> attribute");
}

/* ---------------------------------------------------------------------
   @[before_vinit]: code that runs before the V run time is initialized, such
   as that of a kernel's entry point, which sets up the memory allocator
   before it calls C._vinit_caller(), and the functions that such code
   calls.  It may call only @[before_vinit] functions and C functions, use
   only the globals and constants that the initialization of the modules
   does not set, and not what needs the run time, such as the allocation of
   memory.  The same goes for a @[_constructor] function, which the loader of
   the program calls before main.  */

FnCtx *current_fc;

/* Whether F, or the generic function that F is an instance of, is
   @[before_vinit] or a @[_constructor].  */

bool
fn_is_before_vinit (FnInfo *f)
{
  FnDecl *d = f->decl ? f->decl
	      : f->generic_of ? f->generic_of->decl : nullptr;
  return d && (find_attr (d->attrs, "before_vinit")
	       || find_attr (d->attrs, "_constructor"));
}

/* Whether FC lowers @[before_vinit] code, which is checked.  */

static bool
before_vinit_code_p (FnCtx &fc)
{
  return fc.before_vinit && !fc.discard;
}

/* Whether nothing was reported at LOC yet: a construct that needs the run
   time several times is reported once.  */

static bool
before_vinit_first_report (location_t loc)
{
  static std::set<location_t> reported;
  if (!reported.insert (loc).second)
    return false;
  /* The official compiler has that attribute, but does not check it.  */
  static std::set<location_t> explained;
  if (current_fc && current_fc->constructor_loc != UNKNOWN_LOCATION
      && explained.insert (current_fc->constructor_loc).second)
    inform (current_fc->constructor_loc, "a %<@[_constructor]%> function runs "
	    "before the V run time is initialized, as %<@[before_vinit]%> "
	    "code does");
  return true;
}

static std::string
before_vinit_fn_name (FnInfo *f)
{
  std::string n;
  if (f->recv && !f->is_static_method)
    n = (f->recv->decl ? f->recv->decl->name : f->recv->name) + "."
	+ f->name;
  else if (f->is_static_method && f->decl)
    n = f->decl->static_type + "." + f->name;
  else
    n = f->name;
  if (f->mod && f->mod != comp.builtin && f->mod->path != "main")
    n = f->mod->name + "." + n;
  return n;
}

/* Statement S is a call of C._vinit_caller(), which initializes the run
   time.  */

static bool
vinit_call_p (Stmt *s)
{
  if (s->kind != S_EXPR || !s->expr || s->expr->kind != E_CALL)
    return false;
  Expr *c = s->expr->a;
  return c && c->kind == E_SELECTOR && c->a && c->a->kind == E_IDENT
	 && c->a->name == "C" && c->name == "_vinit_caller"
	 && s->expr->args.empty ();
}

/* FC lowers the body of F: if F is @[before_vinit], its body is
   @[before_vinit] code, up to the statement that calls C._vinit_caller(), if
   any.  Check that the glue functions that panics call are
   @[before_vinit].  The official V compiler has no such attribute.  */

static void
begin_before_vinit (FnCtx &fc, FnInfo *f)
{
  if (flag_v_issue_compatible)
    return;
  /* A freestanding program provides the glue of the run time, through
     which panics print their message and end the program, also when they
     happen before the run time is initialized.  */
  if (const Attr *exp = find_attr (f->decl->attrs, "export"))
    if ((exp->arg == "__v_glue_write" || exp->arg == "__v_glue_exit")
	&& !fn_is_before_vinit (f))
      error_at (f->decl->loc, "%qs, which is exported as %qs, must be "
		"%<@[before_vinit]%>, as panics call it, also before the V "
		"run time is initialized", before_vinit_fn_name (f).c_str (),
		exp->arg.c_str ());
  if (!fn_is_before_vinit (f))
    return;
  fc.before_vinit = true;
  if (find_attr (f->decl->attrs, "_constructor"))
    fc.constructor_loc = f->decl->loc;
  for (Stmt *s : f->decl->body->stmts)
    if (vinit_call_p (s))
      {
	fc.before_vinit_end = s;
	break;
      }
}

/* A call of the V function F at LOC.  */

void
before_vinit_check_call (FnCtx &fc, FnInfo *f, location_t loc)
{
  if (!before_vinit_code_p (fc) || !f || f->is_c || f->is_builtin_intrinsic
      || fn_is_before_vinit (f) || !before_vinit_first_report (loc))
    return;
  std::string n = before_vinit_fn_name (f);
  error_at (loc, "%<@[before_vinit]%> code cannot call %qs, which is not "
	    "%<@[before_vinit]%>", n.c_str ());
  FnDecl *d = f->decl ? f->decl
	      : f->generic_of ? f->generic_of->decl : nullptr;
  if (d)
    inform (d->loc, "%qs is declared here", n.c_str ());
}

/* A call through a function value or an interface (WHAT) at LOC, whose
   callee is not known.  */

void
before_vinit_check_indirect (FnCtx &fc, location_t loc, const char *what)
{
  if (before_vinit_code_p (fc) && before_vinit_first_report (loc))
    error_at (loc, "%<@[before_vinit]%> code cannot call %s, as it cannot be "
	      "known to be %<@[before_vinit]%>", what);
}

/* A use of the constant C at LOC.  */

void
before_vinit_check_const (FnCtx &fc, ConstInfo *c, location_t loc)
{
  if (!before_vinit_code_p (fc) || c->folded || c->is_static
      || is_error (c->type) || !before_vinit_first_report (loc))
    return;
  error_at (loc, "%<@[before_vinit]%> code cannot use the constant %qs, whose "
	    "value is set at run time", c->decl->name.c_str ());
}

/* A use of the global G at LOC.  */

void
before_vinit_check_global (FnCtx &fc, GlobalInfo *g, location_t loc)
{
  if (!before_vinit_code_p (fc) || g->is_c_extern || is_error (g->type))
    return;
  if (g->mod && g->mod->has_init_fn)
    {
      if (before_vinit_first_report (loc))
	error_at (loc, "%<@[before_vinit]%> code cannot use the global %qs, "
		  "which the %<init()%> function of its module may set",
		  g->decl->name.c_str ());
      return;
    }
  if (global_run_time_init (g) && before_vinit_first_report (loc))
    error_at (loc, "%<@[before_vinit]%> code cannot use the global %qs, whose "
	      "initial value is set at run time", g->decl->name.c_str ());
}

/* What @[before_vinit] code that uses the run-time function NAME does, and
   why it cannot, for an error message; empty if that is not known; null if
   @[before_vinit] code can use NAME: comparisons, searches, copies and
   slices of arrays, type tests, powers, and the panics, the failed
   assertions and exit(), which end the program.  */

static const char *
rt_before_vinit_use (const char *name)
{
  static const char *const ok[] = {
    "__v_panic", "__v_panic_at", "__v_panic_index", "__v_panic_slice",
    "__v_panic_substr", "__v_panic_div0", "__v_panic_mod0", "__v_panic_as",
    "__v_panic_as_iface", "__v_panic_none", "__v_panic_err",
    "__v_assert_failed", "__v_exit",
    "__v_str_enter", "__v_str_leave", "__v_string_eq", "__v_string_cmp",
    "__v_string_hash", "__v_array_slice", "__v_array_slice_gated",
    "__v_array_eq_bytes", "__v_array_index_bytes", "__v_copy",
    "__v_iface_is", "__v_ipow", "__v_upow", "__v_fpow", nullptr
  };
  for (const char *const *p = ok; *p; p++)
    if (strcmp (*p, name) == 0)
      return nullptr;
  static const struct { const char *prefix, *use; } uses[] = {
    { "__v_alloc", "allocate memory" },
    { "__v_realloc", "allocate memory" },
    { "__v_memdup", "allocate memory" },
    { "__v_closure_alloc", "make a closure, as that allocates memory" },
    { "__v_closure_new", "make a closure, as that allocates memory" },
    { "__v_free", "free memory" },
    { "__v_print", "print, as that needs the V run time" },
    { "__v_string_slice", "slice a string, as that allocates memory" },
    { "__v_fmt_", "format a value, as that allocates memory" },
    { "__v_string_", "make a string, as that allocates memory" },
    { "__v_runes_to_string", "make a string, as that allocates memory" },
    { "__v_bytes_to_string", "make a string, as that allocates memory" },
    { "__v_array_", "make or change a dynamic array, as that can allocate "
		    "memory" },
    { "__v_map_", "use a map, as that allocates memory" },
    { "__v_iface_c", "cast an interface, as that allocates memory" },
    { "__v_thread_", "start or wait for a thread, as that needs the V run "
		     "time" },
    { "__v_mutex_", "lock shared data, as that needs the V run time" },
    { "__v_chan_", "use a channel, as that needs the V run time" },
    { "__v_recover", "recover from panics, as that needs the V run time" },
    { "__v_panic_current", "recover from panics, as that needs the V run "
			   "time" },
    { "__v_panic_end", "recover from panics, as that needs the V run time" },
    { "__v_panic_resume", "recover from panics, as that needs the V run "
			  "time" },
    { nullptr, nullptr }
  };
  for (auto *u = uses; u->prefix; u++)
    if (strncmp (name, u->prefix, strlen (u->prefix)) == 0)
      return u->use;
  size_t n = strlen (name);
  if (n > 4 && strcmp (name + n - 4, "_str") == 0)
    return "format a value, as that allocates memory";
  return "";
}

/* The code being lowered uses the run-time function NAME (see rt).  */

void
before_vinit_check_rt (const char *name)
{
  FnCtx *fc = current_fc;
  if (!fc || !before_vinit_code_p (*fc))
    return;
  const char *use = rt_before_vinit_use (name);
  if (!use || !before_vinit_first_report (input_location))
    return;
  if (*use)
    error_at (input_location, "%<@[before_vinit]%> code cannot %s", use);
  else
    error_at (input_location, "%<@[before_vinit]%> code cannot use the V "
	      "run-time function %qs", name);
}

} // namespace vfe
