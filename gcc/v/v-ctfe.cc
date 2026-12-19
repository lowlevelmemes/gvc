/* v-ctfe.cc -- Compile-time evaluation of V code.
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

/* V evaluates `$comptime(expr)`, and constant and enum initializers that
   call `@[comptime]` functions, while compiling.  gvc does this natively:
   the requests of the module being compiled are evaluated by a helper
   program, made of the same module compiled with -fv-ctfe=FILE (only the
   code that the requests reach is emitted, and a main() evaluates each
   request and writes its value), linked with the run-time library and the
   module's imported modules.  The front end runs it and embeds the values
   it wrote as constants, so that they can size fixed arrays and number
   enum members too.

   A request whose helper program fails to build is retried on its own,
   after the requests before it, whose values are then passed to the
   helper (a constant that sizes an array must be known to compile code
   that uses the array).  */

#include "v-system.h"
#include "stringpool.h"
#include "stor-layout.h"
#include "fold-const.h"
#include "tree-iterator.h"
#include "gimple-expr.h"
#include "function.h"
#include "varasm.h"
#include "wide-int.h"
#include "v-lower.h"

namespace vfe {

/* ---------------------------------------------------------------------
   Requests and their values.  */

struct CtfeVal
{
  char kind = 'z';
  long long i = 0;
  unsigned long long u = 0, hi = 0;
  std::string s;
  std::vector<CtfeVal *> elems;
};

enum CtfeKind
{
  CK_CONST,	/* A constant's initializer.  */
  CK_ENUM,	/* An enum member's value.  */
  CK_STMT,	/* $comptime(f()) at module scope.  */
  CK_EXPR	/* $comptime(expr) elsewhere.  */
};

struct CtfeReq
{
  int index = 0;
  CtfeKind kind = CK_EXPR;
  Expr *expr = nullptr;		/* The initializer, or the $comptime call.  */
  FileUnit *file = nullptr;
  Module *mod = nullptr;
  VType *enum_type = nullptr;
  EnumDecl *edecl = nullptr;
  bool child = false;		/* Evaluated by a helper program.  */
  bool failed = false;
  bool typing = false;
  bool typed = false;
  bool in_subset = false;	/* Helper mode: evaluate this one.  */
  CtfeVal *val = nullptr;
  VType *type = nullptr;
  location_t loc = UNKNOWN_LOCATION;
};

static std::vector<CtfeReq *> reqs;
#define ctfe_cpu_limit flag_v_ctfe_time_limit
static std::map<Expr *, CtfeReq *> by_expr;

bool
ctfe_child_mode ()
{
  return v_ctfe_file != nullptr;
}

static Expr *
request_value_expr (CtfeReq *r)
{
  if (r->kind == CK_EXPR || r->kind == CK_STMT)
    return r->expr->args.empty () ? nullptr : r->expr->args[0];
  return r->expr;
}

/* ---------------------------------------------------------------------
   Walking the syntax tree.  */

struct Walker
{
  std::function<bool (Expr *)> on_expr;
  std::function<void (Stmt *)> on_stmt;

  void block (Block *b)
  {
    if (b)
      for (auto *s : b->stmts)
	stmt (s);
  }

  void expr (Expr *e)
  {
    if (!e)
      return;
    if (on_expr && !on_expr (e))
      return;
    expr (e->a);
    expr (e->b);
    expr (e->c);
    for (auto *x : e->args)
      expr (x);
    for (auto *x : e->rargs)
      expr (x);
    for (auto &br : e->ifs)
      {
	expr (br.cond);
	block (br.body);
      }
    for (auto &mb : e->matches)
      {
	for (auto *p : mb.patterns)
	  expr (p);
	block (mb.body);
      }
    for (auto &sb : e->selects)
      {
	stmt (sb.stmt);
	expr (sb.timeout);
	block (sb.body);
      }
    block (e->block);
    if (e->fn)
      block (e->fn->body);
  }

  void stmt (Stmt *s)
  {
    if (!s)
      return;
    if (on_stmt)
      on_stmt (s);
    for (auto *x : s->lhs)
      expr (x);
    for (auto *x : s->rhs)
      expr (x);
    expr (s->expr);
    expr (s->msg);
    stmt (s->init);
    stmt (s->post);
    block (s->body);
    stmt (s->else_stmt);
  }
};

static bool
is_comptime_call (Expr *e)
{
  return e && e->kind == E_COMPTIME_CALL && e->name == "comptime";
}

static bool
has_comptime_attr (FnInfo *f)
{
  return f && f->decl && find_attr (f->decl->attrs, "comptime");
}

/* Whether the call E calls a function marked @[comptime].  */

static bool
calls_comptime_fn (Module *m, FileUnit *fu, Expr *e)
{
  Expr *callee = e->a;
  if (!callee)
    return false;
  if (callee->kind == E_IDENT)
    {
      Module *target = m;
      if (!callee->mod.empty ())
	{
	  FileScope &fs = file_scope (fu);
	  auto it = fs.aliases.find (callee->mod);
	  if (it == fs.aliases.end ())
	    return false;
	  target = it->second;
	}
      auto it = target->fns.find (callee->name);
      if (it != target->fns.end ())
	return has_comptime_attr (it->second);
      FileScope &fs = file_scope (fu);
      import_symbol (fs, callee->name);
      auto si = fs.symbols.find (callee->name);
      if (si != fs.symbols.end ())
	{
	  auto f = si->second.first->fns.find (si->second.second);
	  return f != si->second.first->fns.end ()
		 && has_comptime_attr (f->second);
	}
      return false;
    }
  if (callee->kind == E_SELECTOR)
    {
      if (callee->a && callee->a->kind == E_IDENT && callee->a->mod.empty ())
	{
	  FileScope &fs = file_scope (fu);
	  auto it = fs.aliases.find (callee->a->name);
	  if (it != fs.aliases.end ())
	    {
	      auto f = it->second->fns.find (callee->name);
	      return f != it->second->fns.end ()
		     && has_comptime_attr (f->second);
	    }
	}
      /* A method call: any method of that name marked @[comptime].  */
      for (auto &kv : comp.modules)
	for (auto *f : kv.second->all_fns)
	  if (f->recv && f->name == callee->name && has_comptime_attr (f))
	    return true;
    }
  return false;
}

/* Whether the constant or enum initializer E is evaluated during
   compilation.  */

static bool
wants_ctfe (Module *m, FileUnit *fu, Expr *e)
{
  bool found = false;
  Walker w;
  w.on_expr = [&] (Expr *x) {
    if (found)
      return false;
    if (is_comptime_call (x))
      found = true;
    else if (x->kind == E_CALL && calls_comptime_fn (m, fu, x))
      found = true;
    return !found && x->kind != E_FN_LIT;
  };
  w.expr (e);
  return found;
}

/* The names of the local variables and parameters of a function.  */

static void
collect_locals (FnDecl *fd, std::set<std::string> &out)
{
  if (fd->is_method && !fd->receiver.name.empty ())
    out.insert (fd->receiver.name);
  for (auto &p : fd->sig.params)
    out.insert (p.name);
  for (auto &c : fd->captures)
    out.insert (c.name);
  out.insert ("it");
  out.insert ("err");
  out.insert ("index");
  Walker w;
  w.on_stmt = [&] (Stmt *s) {
    if (s->kind == S_DECL)
      for (auto *x : s->lhs)
	if (x && x->kind == E_IDENT)
	  out.insert (x->name);
    if (s->kind == S_FOR_IN)
      {
	if (!s->key_var.empty ())
	  out.insert (s->key_var);
	if (!s->val_var.empty ())
	  out.insert (s->val_var);
      }
  };
  w.on_expr = [&] (Expr *x) {
    for (auto &br : x->ifs)
      for (auto &g : br.guard_vars)
	out.insert (g);
    for (auto &mb : x->matches)
      if (!mb.bind_name.empty ())
	out.insert (mb.bind_name);
    if (x->kind == E_LAMBDA)
      for (auto &n : x->names)
	out.insert (n);
    if (x->kind == E_FN_LIT && x->fn)
      {
	for (auto &p : x->fn->sig.params)
	  out.insert (p.name);
	for (auto &c : x->fn->captures)
	  out.insert (c.name);
      }
    return true;
  };
  w.block (fd->body);
}

/* Whether E uses one of the LOCALS: RUNTIME is set for a use of its
   value, TYPEQ for a use in a type query (sizeof...).  */

static void
local_uses (Expr *e, const std::set<std::string> &locals, bool in_type,
	    bool &runtime, bool &typeq)
{
  if (!e)
    return;
  if (e->kind == E_IDENT && e->mod.empty () && locals.count (e->name))
    {
      (in_type ? typeq : runtime) = true;
      return;
    }
  if (e->kind == E_FN_LIT)
    {
      if (e->fn)
	for (auto &c : e->fn->captures)
	  if (locals.count (c.name))
	    runtime = true;
      return;
    }
  if (e->kind == E_LAMBDA)
    return;
  if (e->kind == E_SIZEOF || e->kind == E_TYPEOF || e->kind == E_OFFSETOF
      || e->kind == E_ISREFTYPE)
    in_type = true;
  local_uses (e->a, locals, in_type, runtime, typeq);
  local_uses (e->b, locals, in_type, runtime, typeq);
  local_uses (e->c, locals, in_type, runtime, typeq);
  for (auto *x : e->args)
    local_uses (x, locals, in_type, runtime, typeq);
  for (auto *x : e->rargs)
    local_uses (x, locals, in_type, runtime, typeq);
  for (auto &br : e->ifs)
    local_uses (br.cond, locals, in_type, runtime, typeq);
}

/* Whether E mentions one of the type parameters PARAMS.  */

static bool
mentions_type_params (Expr *e, const std::vector<std::string> &params)
{
  if (params.empty ())
    return false;
  std::string text = expr_to_string (e);
  for (auto &p : params)
    {
      size_t pos = 0;
      while ((pos = text.find (p, pos)) != std::string::npos)
	{
	  bool l = pos == 0 || !(ISALNUM (text[pos - 1])
				 || text[pos - 1] == '_');
	  size_t end = pos + p.size ();
	  bool r = end >= text.size () || !(ISALNUM (text[end])
					    || text[end] == '_');
	  if (l && r)
	    return true;
	  pos = end;
	}
    }
  return false;
}

static CtfeReq *
add_request (CtfeKind kind, Expr *e, FileUnit *fu, Module *m, location_t loc)
{
  CtfeReq *r = new CtfeReq ();
  r->index = (int) reqs.size ();
  r->kind = kind;
  r->expr = e;
  r->file = fu;
  r->mod = m;
  r->loc = loc;
  r->child = true;
  reqs.push_back (r);
  by_expr[e] = r;
  return r;
}

/* The $comptime(...) requests in the body of a function.  */

static void
collect_fn (Module *m, FnInfo *f, FnDecl *fd)
{
  if (!fd->body)
    return;
  std::vector<std::string> tparams = fd->generic_params;
  if (f)
    {
      if (f->recv && f->recv->is_generic_template)
	for (auto &p : f->recv->generic_params)
	  tparams.push_back (p);
    }
  std::set<std::string> locals;
  bool locals_done = false;
  Walker w;
  w.on_expr = [&] (Expr *x) {
    if (!is_comptime_call (x))
      return true;
    if (x->args.size () != 1)
      return false;
    CtfeReq *r = add_request (CK_EXPR, x, fd->file, m, x->loc);
    if (!locals_done)
      {
	collect_locals (fd, locals);
	locals_done = true;
      }
    bool runtime = false, typeq = false;
    local_uses (x->args[0], locals, false, runtime, typeq);
    if (runtime || typeq || mentions_type_params (x->args[0], tparams))
      r->child = false;
    return false;
  };
  w.block (fd->body);
}

void
ctfe_collect (Module *m)
{
  std::map<FnDecl *, FnInfo *> infos;
  for (auto *f : m->all_fns)
    if (f->decl)
      infos[f->decl] = f;
  for (auto *fu : m->files)
    {
      for (auto *d : fu->decls)
	switch (d->kind)
	  {
	  case D_CONST:
	    {
	      ConstDecl *cd = static_cast<ConstDecl *> (d);
	      if (cd->value && wants_ctfe (m, fu, cd->value))
		add_request (CK_CONST, cd->value, fu, m, cd->loc);
	      break;
	    }
	  case D_ENUM:
	    {
	      EnumDecl *ed = static_cast<EnumDecl *> (d);
	      for (auto &f : ed->fields)
		if (f.value && wants_ctfe (m, fu, f.value))
		  {
		    CtfeReq *r = add_request (CK_ENUM, f.value, fu, m,
					      f.loc);
		    r->edecl = ed;
		  }
	      break;
	    }
	  case D_FN:
	    {
	      FnDecl *fd = static_cast<FnDecl *> (d);
	      if (fd->is_c || (fd->sig.ret && fd->sig.ret->kind == TR_TYPE))
		break;
	      auto it = infos.find (fd);
	      collect_fn (m, it == infos.end () ? nullptr : it->second, fd);
	      break;
	    }
	  case D_STRUCT:
	    {
	      StructDecl *sd = static_cast<StructDecl *> (d);
	      if (!sd->generic_params.empty ())
		break;
	      for (auto &fld : sd->fields)
		{
		  Walker w;
		  w.on_expr = [&] (Expr *x) {
		    if (!is_comptime_call (x))
		      return true;
		    if (x->args.size () == 1)
		      add_request (CK_EXPR, x, fu, m, x->loc);
		    return false;
		  };
		  w.expr (fld.def);
		}
	      break;
	    }
	  default:
	    break;
	  }
      for (auto *s : fu->comptime_stmts)
	if (s->expr->args.size () == 1)
	  add_request (CK_STMT, s->expr, fu, m, s->expr->loc);
	else
	  error_at (s->expr->loc, "%<$comptime%> takes one expression");
    }
}

/* ---------------------------------------------------------------------
   The text format of values.  */

struct Reader
{
  const std::string &s;
  size_t p = 0;
  bool bad = false;
  Reader (const std::string &str) : s (str) {}

  void skip ()
  {
    while (p < s.size () && (s[p] == ' ' || s[p] == '\n'))
      p++;
  }

  bool at_end ()
  {
    skip ();
    return p >= s.size ();
  }

  std::string word ()
  {
    skip ();
    size_t b = p;
    while (p < s.size () && s[p] != ' ' && s[p] != '\n')
      p++;
    if (b == p)
      bad = true;
    return s.substr (b, p - b);
  }

  long long num ()
  {
    std::string w = word ();
    return strtoll (w.c_str (), nullptr, 10);
  }

  unsigned long long unum (int base = 10)
  {
    std::string w = word ();
    return strtoull (w.c_str (), nullptr, base);
  }

  CtfeVal *value (int depth = 0)
  {
    CtfeVal *v = new CtfeVal ();
    std::string tag = word ();
    if (bad || tag.size () != 1 || depth > 10000)
      {
	bad = true;
	return v;
      }
    v->kind = tag[0];
    switch (v->kind)
      {
      case 'i':
	v->i = num ();
	break;
      case 'u':
	v->u = unum ();
	break;
      case 'w':
	v->hi = unum (16);
	v->u = unum (16);
	break;
      case 'f':
	v->u = unum (16);
	break;
      case 's':
	{
	  long long n = num ();
	  if (p < s.size () && s[p] == ' ')
	    p++;
	  if (n < 0 || p + n > s.size ())
	    {
	      bad = true;
	      break;
	    }
	  v->s = s.substr (p, n);
	  p += n;
	  break;
	}
      case 'a':
      case 't':
	{
	  long long n = num ();
	  for (long long k = 0; k < n && !bad; k++)
	    v->elems.push_back (value (depth + 1));
	  break;
	}
      case 'm':
	{
	  long long n = num ();
	  for (long long k = 0; k < 2 * n && !bad; k++)
	    v->elems.push_back (value (depth + 1));
	  break;
	}
      case 'o':
      case 'v':
	v->i = num ();
	v->elems.push_back (value (depth + 1));
	break;
      case 'n':
      case 'z':
	num ();
	break;
      default:
	bad = true;
      }
    return v;
  }
};

static void
write_value (std::string &out, CtfeVal *v)
{
  char buf[64];
  switch (v->kind)
    {
    case 'i':
      snprintf (buf, sizeof buf, "i %lld ", v->i);
      out += buf;
      break;
    case 'u':
      snprintf (buf, sizeof buf, "u %llu ", v->u);
      out += buf;
      break;
    case 'w':
      snprintf (buf, sizeof buf, "w %llx %llx ", v->hi, v->u);
      out += buf;
      break;
    case 'f':
      snprintf (buf, sizeof buf, "f %llx ", v->u);
      out += buf;
      break;
    case 's':
      snprintf (buf, sizeof buf, "s %lu ", (unsigned long) v->s.size ());
      out += buf;
      out += v->s;
      out += ' ';
      break;
    case 'a':
    case 't':
    case 'm':
      snprintf (buf, sizeof buf, "%c %lu ", v->kind,
		(unsigned long) (v->kind == 'm' ? v->elems.size () / 2
				 : v->elems.size ()));
      out += buf;
      for (auto *e : v->elems)
	write_value (out, e);
      break;
    case 'o':
    case 'v':
      snprintf (buf, sizeof buf, "%c %lld ", v->kind, v->i);
      out += buf;
      write_value (out, v->elems[0]);
      break;
    default:
      snprintf (buf, sizeof buf, "%c 0 ", v->kind);
      out += buf;
    }
}

static bool
read_file (const char *path, std::string &out)
{
  FILE *f = fopen (path, "rb");
  if (!f)
    return false;
  char buf[65536];
  size_t n;
  while ((n = fread (buf, 1, sizeof buf, f)) > 0)
    out.append (buf, n);
  fclose (f);
  return true;
}

/* ---------------------------------------------------------------------
   Embedding values.  */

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

static bool
mismatch (CtfeVal *v, const char *kinds, location_t loc)
{
  if (strchr (kinds, v->kind))
    return false;
  error_at (loc, "internal error: unexpected compile-time value");
  return true;
}

static Value materialize (FnCtx &fc, CtfeVal *v, VType *t, location_t loc);

static tree
int_value (CtfeVal *v, tree gt)
{
  if (v->kind == 'w')
    {
      HOST_WIDE_INT limbs[2] = { (HOST_WIDE_INT) v->u,
				 (HOST_WIDE_INT) v->hi };
      return wide_int_to_tree (gt, wide_int::from_array
			       (limbs, 2, TYPE_PRECISION (gt)));
    }
  if (v->kind == 'i')
    return build_int_cst (gt, v->i);
  return wide_int_to_tree (gt, wi::uhwi (v->u, TYPE_PRECISION (gt)));
}

static Value
materialize (FnCtx &fc, CtfeVal *v, VType *t, location_t loc)
{
  VType *u = unalias (t);
  tree gt = gcc_type (t);
  switch (u->kind)
    {
    case TK_BOOL:
      if (mismatch (v, "iu", loc))
	return error_value ();
      return Value (build_int_cst (gt, v->u != 0 || v->i != 0), t);
    case TK_INT:
    case TK_ENUM:
      if (mismatch (v, "iuw", loc))
	return error_value ();
      return Value (int_value (v, gt), t);
    case TK_FLOAT:
      {
	if (mismatch (v, "f", loc))
	  return error_value ();
	tree bits_t = TYPE_PRECISION (gt) == 32 ? unsigned_intSI_type_node
						: unsigned_intDI_type_node;
	tree bits = wide_int_to_tree (bits_t,
				      wi::uhwi (v->u, TYPE_PRECISION (bits_t)));
	tree r = fold_build1 (VIEW_CONVERT_EXPR, gt, bits);
	return Value (r, t);
      }
    case TK_STRING:
      {
	if (mismatch (v, "s", loc))
	  return error_value ();
	tree s = build_v_string (v->s);
	return Value (s, t);
      }
    case TK_ARRAY:
      {
	if (mismatch (v, "a", loc))
	  return error_value ();
	std::vector<tree> elems;
	for (auto *e : v->elems)
	  {
	    Value ev = materialize (fc, e, u->elem, loc);
	    if (!ev.ok ())
	      return error_value ();
	    elems.push_back (ev.t);
	  }
	Value r = make_array_from (fc, t, elems);
	if (elems.empty ())
	  r = zero_val (t);
	return r;
      }
    case TK_FIXED:
      {
	if (mismatch (v, "a", loc))
	  return error_value ();
	vec<constructor_elt, va_gc> *ce = NULL;
	bool constant = true;
	for (size_t k = 0; k < v->elems.size (); k++)
	  {
	    Value ev = materialize (fc, v->elems[k], u->elem, loc);
	    if (!ev.ok ())
	      return error_value ();
	    if (!TREE_CONSTANT (ev.t))
	      constant = false;
	    CONSTRUCTOR_APPEND_ELT (ce, size_int (k), ev.t);
	  }
	tree c = build_constructor (gt, ce);
	TREE_CONSTANT (c) = constant;
	TREE_STATIC (c) = constant;
	return Value (c, t);
      }
    case TK_MAP:
      {
	if (mismatch (v, "m", loc))
	  return error_value ();
	VType *kt = u->elem, *vt = u->elem2;
	tree m = fc.tmp (ptr_type_node);
	v_mark_addressable (m);
	int kis = unalias (kt)->kind == TK_STRING;
	fc.add (build2 (MODIFY_EXPR, ptr_type_node, m,
			build_call_n (rt ("__v_map_new"), 3,
				      elem_size_tree (kt), elem_size_tree (vt),
				      build_int_cst (integer_type_node, kis))));
	for (size_t k = 0; k + 1 < v->elems.size (); k += 2)
	  {
	    Value kv = materialize (fc, v->elems[k], kt, loc);
	    Value vv = materialize (fc, v->elems[k + 1], vt, loc);
	    if (!kv.ok () || !vv.ok ())
	      return error_value ();
	    tree kp = map_key_ptr (fc, kv, kt);
	    tree vtmp = fc.tmp (gcc_type (vt));
	    v_mark_addressable (vtmp);
	    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (vtmp), vtmp, vv.t));
	    fc.add (build_call_n (rt ("__v_map_set"), 6,
				  build_fold_addr_expr (m), kp,
				  build_fold_addr_expr (vtmp),
				  elem_size_tree (kt), elem_size_tree (vt),
				  build_int_cst (integer_type_node, kis)));
	  }
	return Value (m, t);
      }
    case TK_STRUCT:
      {
	if (mismatch (v, "t", loc))
	  return error_value ();
	complete_struct (u);
	if (!u->st || v->elems.size () != u->st->fields.size ())
	  {
	    error_at (loc, "internal error: compile-time struct value does "
			   "not match %qs", t->name.c_str ());
	    return error_value ();
	  }
	vec<constructor_elt, va_gc> *ce = NULL;
	for (size_t k = 0; k < v->elems.size (); k++)
	  {
	    const FieldInfo &fi = u->st->fields[k];
	    Value fv = materialize (fc, v->elems[k], fi.type, loc);
	    if (!fv.ok ())
	      return error_value ();
	    CONSTRUCTOR_APPEND_ELT (ce, fi.field, fv.t);
	  }
	return Value (build_constructor (gt, ce), t);
      }
    case TK_TUPLE:
      {
	if (mismatch (v, "t", loc))
	  return error_value ();
	vec<constructor_elt, va_gc> *ce = NULL;
	tree f = TYPE_FIELDS (gt);
	for (size_t k = 0; k < v->elems.size () && f; k++, f = DECL_CHAIN (f))
	  {
	    Value fv = materialize (fc, v->elems[k], u->elems[k], loc);
	    if (!fv.ok ())
	      return error_value ();
	    CONSTRUCTOR_APPEND_ELT (ce, f, fv.t);
	  }
	return Value (build_constructor (gt, ce), t);
      }
    case TK_OPTION:
      {
	if (mismatch (v, "on", loc))
	  return error_value ();
	if (v->kind == 'n')
	  return option_none (t);
	if (unalias (u->elem)->kind == TK_VOID)
	  {
	    tree o = fc.tmp (gt);
	    fc.add (build2 (MODIFY_EXPR, gt, o, build_constructor (gt, NULL)));
	    return Value (o, t);
	  }
	Value pv = materialize (fc, v->elems[0], u->elem, loc);
	if (!pv.ok ())
	  return error_value ();
	return wrap_option (fc, pv, t, loc);
      }
    case TK_RESULT:
      {
	if (unalias (u->elem)->kind == TK_VOID)
	  {
	    tree o = fc.tmp (gt);
	    fc.add (build2 (MODIFY_EXPR, gt, o, build_constructor (gt, NULL)));
	    return Value (o, t);
	  }
	Value pv = materialize (fc, v, u->elem, loc);
	if (!pv.ok ())
	  return error_value ();
	return convert_to (fc, pv, t, loc);
      }
    case TK_SUM:
      {
	if (mismatch (v, "v", loc))
	  return error_value ();
	const std::vector<VType *> &vs = sum_variants (u);
	if (v->i < 0 || v->i >= (long long) vs.size ())
	  return error_value ();
	VType *vt = vs[v->i];
	tree tf = find_field (gt, "_typ");
	vec<constructor_elt, va_gc> *ce = NULL;
	CONSTRUCTOR_APPEND_ELT (ce, tf, build_int_cst (TREE_TYPE (tf), v->i));
	if (vt && unalias (vt)->kind != TK_VOID)
	  {
	    Value pv = materialize (fc, v->elems[0], vt, loc);
	    if (!pv.ok ())
	      return error_value ();
	    tree uf = find_field (gt, "_u");
	    char nm[32];
	    snprintf (nm, sizeof nm, "_v%d", (int) v->i);
	    tree pf = find_field (TREE_TYPE (uf), nm);
	    vec<constructor_elt, va_gc> *ue = NULL;
	    CONSTRUCTOR_APPEND_ELT (ue, pf, pv.t);
	    CONSTRUCTOR_APPEND_ELT (ce, uf,
				   build_constructor (TREE_TYPE (uf), ue));
	  }
	return Value (build_constructor (gt, ce), t);
      }
    case TK_VOID:
      return Value (build_empty_stmt (loc), bt.void_);
    default:
      error_at (loc, "a compile-time value of type %qs cannot be embedded "
		     "in the program", t->name.c_str ());
      return error_value ();
    }
}

/* The integer type of the enum of request R, without resolving the enum
   (which needs the value of R).  */

static VType *
enum_base (CtfeReq *r)
{
  if (r->edecl && r->edecl->base)
    {
      TypeCtx ctx;
      ctx.mod = r->mod;
      ctx.file = r->file;
      VType *t = resolve_type (r->edecl->base, ctx);
      if (t && !is_error (t))
	return t;
    }
  return bt.int_;
}

/* The type of the value of request R.  */

static VType *
request_type (CtfeReq *r, FnCtx *outer)
{
  if (r->typed)
    return r->type;
  if (r->typing)
    return nullptr;
  r->typing = true;
  FnCtx fc;
  fc.mod = r->mod;
  fc.file = r->file;
  if (outer)
    fc.subst = outer->subst;
  fc.discard = true;
  fc.push_scope ();
  fc.push_stmts ();
  VType *expected = r->kind == CK_ENUM ? enum_base (r) : nullptr;
  Value v = lower_expr (fc, request_value_expr (r), expected);
  fc.pop_stmts ();
  v = default_literal (v);
  r->typing = false;
  r->typed = true;
  r->type = v.ok () ? v.type : nullptr;
  return r->type;
}

/* The lowering of E, when it is a request whose value is known.  */

bool
ctfe_lower (FnCtx &fc, Expr *e, Value *out)
{
  if (by_expr.empty ())
    return false;
  auto it = by_expr.find (e);
  if (it == by_expr.end ())
    return false;
  CtfeReq *r = it->second;
  if (r->typing)
    return false;
  if (r->failed)
    {
      *out = error_value ();
      return true;
    }
  if (!r->val)
    return false;
  VType *t = request_type (r, &fc);
  if (!t)
    {
      *out = error_value ();
      return true;
    }
  *out = materialize (fc, r->val, t, e->loc);
  return true;
}

/* The integer value of E, when it is a request whose value is known.  */

bool
ctfe_int_value (Expr *e, long long *v)
{
  if (by_expr.empty ())
    return false;
  auto it = by_expr.find (e);
  if (it == by_expr.end () || !it->second->val)
    return false;
  CtfeVal *cv = it->second->val;
  switch (cv->kind)
    {
    case 'i':
      *v = cv->i;
      return true;
    case 'u':
      *v = (long long) cv->u;
      return true;
    case 'w':
      *v = (long long) cv->u;
      return true;
    default:
      return false;
    }
}

/* Lower a $comptime(...) call whose value is not known: in a helper
   program, evaluate it at run time; otherwise its value must fold to a
   constant.  */

Value
ctfe_lower_call (FnCtx &fc, Expr *e, VType *expected)
{
  Value known;
  if (ctfe_lower (fc, e, &known))
    return known;
  if (e->args.size () != 1)
    {
      error_at (e->loc, "%<$comptime%> takes one expression");
      return error_value ();
    }
  Expr *arg = e->args[0];
  if (ctfe_child_mode () || fc.discard)
    return lower_expr (fc, arg, expected);
  /* Run-time values are not available during compilation.  */
  bool bad = false;
  std::function<void (Expr *, bool)> check = [&] (Expr *x, bool in_type) {
    if (!x || bad)
      return;
    if (x->kind == E_IDENT && x->mod.empty () && !in_type
	&& !fc.ct.count (x->name) && fc.lookup_var (x->name))
      {
	error_at (x->loc, "%qs is a run-time value: it cannot be used in a "
			  "compile-time expression", x->name.c_str ());
	inform (e->loc, "move the %<$comptime%> request to where the value "
			"is a constant, such as the call site");
	bad = true;
	return;
      }
    if (x->kind == E_FN_LIT || x->kind == E_LAMBDA)
      return;
    if (x->kind == E_SIZEOF || x->kind == E_TYPEOF || x->kind == E_OFFSETOF
	|| x->kind == E_ISREFTYPE)
      in_type = true;
    check (x->a, in_type);
    check (x->b, in_type);
    check (x->c, in_type);
    for (auto *y : x->args)
      check (y, in_type);
    for (auto *y : x->rargs)
      check (y, in_type);
  };
  check (arg, false);
  if (bad)
    return error_value ();
  Value v = lower_expr (fc, arg, expected);
  if (!v.ok ())
    return v;
  tree t = v.t;
  STRIP_NOPS (t);
  bool constant = TREE_CODE (t) == INTEGER_CST || TREE_CODE (t) == REAL_CST
		  || (TREE_CODE (t) == CONSTRUCTOR && TREE_CONSTANT (t))
		  || unalias (v.type)->kind == TK_VOID;
  if (!constant)
    {
      error_at (e->loc, "this expression cannot be evaluated at compile "
			"time");
      inform (e->loc, "a %<$comptime%> request in a generic function can "
		      "only use values that are constant for every "
		      "instance");
      return error_value ();
    }
  return v;
}

/* ---------------------------------------------------------------------
   The helper program (-fv-ctfe).  */

/* Compile-time evaluation runs pure V code only: in a helper program, the
   operations that it rejects (input and output, C functions, mutable
   globals) stop the evaluation when the user's code reaches them.  Return
   the statement that does that, or NULL_TREE.  */

tree
ctfe_forbid (FnCtx &fc, location_t loc, const std::string &what)
{
  if (!ctfe_child_mode () || fc.discard || !fc.mod
      || (fc.mod->is_vlib && !fc.mod->is_current))
    return NULL_TREE;
  std::string msg = loc_file (loc) + ":" + std::to_string (loc_line (loc))
		    + ": compile-time evaluation cannot " + what;
  return build_call_n (rt ("__v_ctfe_fail"), 1, build_v_string (msg));
}

static std::map<VType *, tree> ser_fns;
static tree ser_fn (VType *t);

static tree
fn_addr (tree decl)
{
  return fold_convert (ptr_type_node, build_fold_addr_expr (decl));
}

static tree
call_ser (VType *t, tree addr)
{
  return build_call_n (ser_fn (t), 1, fold_convert (ptr_type_node, addr));
}

static tree
tag (int c, long long n)
{
  return build_call_n (rt ("__v_ctfe_tag"), 2, isize_cst (c), isize_cst (n));
}

static void
gen_ser_body (tree decl, VType *t, tree p)
{
  FnCtx fc;
  fc.fndecl = decl;
  fc.ret = bt.void_;
  current_function_decl = decl;
  allocate_struct_function (decl, false);
  fc.push_scope ();
  fc.push_stmts ();
  VType *u = unalias (t);
  tree gt = gcc_type (t);
  tree px = build_simple_mem_ref (fold_convert (build_pointer_type (gt), p));
  switch (u->kind)
    {
    case TK_BOOL:
      fc.add (build_call_n (rt ("__v_ctfe_u"), 1,
			    fold_convert (long_long_unsigned_type_node, px)));
      break;
    case TK_INT:
    case TK_ENUM:
      {
	tree it = gt;
	if (u->kind == TK_ENUM)
	  {
	    resolve_enum (u);
	    it = gcc_type (u->en->base);
	  }
	if (TYPE_PRECISION (it) > 64)
	  {
	    tree x = fold_convert (it, px);
	    tree hi = fold_convert (long_long_unsigned_type_node,
				    build2 (RSHIFT_EXPR, it, x,
					    build_int_cst (integer_type_node,
							   64)));
	    tree lo = fold_convert (long_long_unsigned_type_node, x);
	    fc.add (build_call_n (rt ("__v_ctfe_w"), 2, hi, lo));
	  }
	else if (TYPE_UNSIGNED (it))
	  fc.add (build_call_n (rt ("__v_ctfe_u"), 1,
				fold_convert (long_long_unsigned_type_node,
					      fold_convert (it, px))));
	else
	  fc.add (build_call_n (rt ("__v_ctfe_i"), 1,
				fold_convert (long_long_integer_type_node,
					      fold_convert (it, px))));
	break;
      }
    case TK_FLOAT:
      {
	tree bits_t = TYPE_PRECISION (gt) == 32 ? unsigned_intSI_type_node
						: unsigned_intDI_type_node;
	tree bits = build1 (VIEW_CONVERT_EXPR, bits_t, px);
	fc.add (build_call_n (rt ("__v_ctfe_f"), 1,
			      fold_convert (long_long_unsigned_type_node,
					    bits)));
	break;
      }
    case TK_STRING:
      fc.add (build_call_n (rt ("__v_ctfe_s"), 1, px));
      break;
    case TK_ARRAY:
      fc.add (build_call_n (rt ("__v_ctfe_array"), 2,
			    fold_convert (build_pointer_type
					  (gcc_array_type ()), p),
			    fn_addr (ser_fn (u->elem))));
      break;
    case TK_FIXED:
      fc.add (build_call_n (rt ("__v_ctfe_fixed"), 4, p,
			    isize_cst (u->len), elem_size_tree (u->elem),
			    fn_addr (ser_fn (u->elem))));
      break;
    case TK_MAP:
      fc.add (build_call_n (rt ("__v_ctfe_map"), 3,
			    fold_convert (ptr_type_node, px),
			    fn_addr (ser_fn (u->elem)),
			    fn_addr (ser_fn (u->elem2))));
      break;
    case TK_STRUCT:
      complete_struct (u);
      if (!u->st || u->st->is_union || u->is_c)
	goto unsupported;
      fc.add (tag ('t', u->st->fields.size ()));
      for (auto &fi : u->st->fields)
	fc.add (call_ser (fi.type,
			  build_fold_addr_expr
			    (build3 (COMPONENT_REF, TREE_TYPE (fi.field), px,
				     fi.field, NULL_TREE))));
      break;
    case TK_TUPLE:
      {
	fc.add (tag ('t', u->elems.size ()));
	tree f = TYPE_FIELDS (gt);
	for (size_t k = 0; k < u->elems.size () && f;
	     k++, f = DECL_CHAIN (f))
	  fc.add (call_ser (u->elems[k],
			    build_fold_addr_expr
			      (build3 (COMPONENT_REF, TREE_TYPE (f), px, f,
				       NULL_TREE))));
	break;
      }
    case TK_OPTION:
    case TK_RESULT:
      {
	tree ok = build2 (EQ_EXPR, boolean_type_node, component (px, "state"),
			  build_int_cst (unsigned_char_type_node, 0));
	tree payload;
	if (unalias (u->elem)->kind == TK_VOID)
	  payload = tag ('z', 0);
	else
	  payload = call_ser (u->elem,
			      build_fold_addr_expr (component (px, "data")));
	tree okb, nob;
	if (u->kind == TK_OPTION)
	  {
	    okb = alloc_stmt_list ();
	    append_to_statement_list (tag ('o', 0), &okb);
	    append_to_statement_list (payload, &okb);
	    nob = tag ('n', 0);
	  }
	else
	  {
	    okb = payload;
	    nob = build_call_n (rt ("__v_ctfe_fail"), 1,
				build_v_string ("the expression returned an "
						"error that it did not "
						"handle"));
	  }
	fc.add (build3 (COND_EXPR, void_type_node, ok, okb, nob));
	break;
      }
    case TK_SUM:
      {
	const std::vector<VType *> &vs = sum_variants (u);
	tree chain = build_call_n (rt ("__v_ctfe_fail"), 1,
				   build_v_string ("invalid sum type value"));
	for (size_t k = vs.size (); k-- > 0;)
	  {
	    tree br = alloc_stmt_list ();
	    append_to_statement_list (tag ('v', k), &br);
	    if (!vs[k] || unalias (vs[k])->kind == TK_VOID)
	      append_to_statement_list (tag ('z', 0), &br);
	    else
	      {
		char nm[32];
		snprintf (nm, sizeof nm, "_v%u", (unsigned) k);
		tree uf = component (px, "_u");
		tree pf = find_field (TREE_TYPE (uf), nm);
		append_to_statement_list
		  (call_ser (vs[k], build_fold_addr_expr
				      (build3 (COMPONENT_REF, TREE_TYPE (pf),
					       uf, pf, NULL_TREE))), &br);
	      }
	    tree tf = component (px, "_typ");
	    chain = build3 (COND_EXPR, void_type_node,
			    build2 (EQ_EXPR, boolean_type_node, tf,
				    build_int_cst (TREE_TYPE (tf), k)),
			    br, chain);
	  }
	fc.add (chain);
	break;
      }
    case TK_VOID:
      fc.add (tag ('z', 0));
      break;
    default:
    unsupported:
      fc.add (build_call_n (rt ("__v_ctfe_fail"), 1,
			    build_v_string ("a value of type " + t->name
					    + " cannot be embedded in the "
					    "program")));
      break;
    }
  tree body = fc.pop_stmts ();
  finish_function (decl, body, fc.vars);
}

static tree
ser_fn (VType *t)
{
  auto it = ser_fns.find (t);
  if (it != ser_fns.end ())
    return it->second;
  tree ft = build_function_type_list (void_type_node, ptr_type_node,
				      NULL_TREE);
  char nm[32];
  snprintf (nm, sizeof nm, "__v_ctfe_ser_%u", (unsigned) ser_fns.size ());
  tree decl = new_function (nm, ft, false, false);
  ser_fns[t] = decl;
  tree p = build_decl (UNKNOWN_LOCATION, PARM_DECL, get_identifier ("p"),
		       ptr_type_node);
  DECL_ARG_TYPE (p) = ptr_type_node;
  DECL_CONTEXT (p) = decl;
  DECL_ARGUMENTS (decl) = p;
  queue_job ([=] () { gen_ser_body (decl, t, p); });
  return decl;
}

/* The function that evaluates request R and writes its value.  */

static tree
emit_request_fn (CtfeReq *r)
{
  tree ft = build_function_type_list (void_type_node, NULL_TREE);
  char nm[32];
  snprintf (nm, sizeof nm, "__v_ctfe_req_%d", r->index);
  tree decl = new_function (nm, ft, false, false);
  FnCtx fc;
  fc.mod = r->mod;
  fc.file = r->file;
  fc.fndecl = decl;
  fc.ret = bt.void_;
  current_function_decl = decl;
  allocate_struct_function (decl, false);
  input_location = r->loc;
  fc.push_scope ();
  fc.push_stmts ();
  VType *expected = r->kind == CK_ENUM ? enum_base (r) : nullptr;
  Value v = lower_expr (fc, request_value_expr (r), expected);
  v = default_literal (v);
  if (v.ok ())
    {
      if (expected)
	v = convert_to (fc, v, expected, r->loc);
      if (v.ok () && unalias (v.type)->kind == TK_VOID)
	{
	  fc.add (v.t);
	  fc.add (tag ('z', 0));
	}
      else if (v.ok ())
	{
	  tree tmp = fc.tmp_for (v.type);
	  v_mark_addressable (tmp);
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, v.t));
	  fc.add (call_ser (v.type, build_fold_addr_expr (tmp)));
	}
    }
  tree body = fc.pop_stmts ();
  finish_function (decl, body, fc.vars);
  return decl;
}

static void read_request_file (const char *path);

/* The enum type each enum request belongs to.  */

static void
find_enum_types ()
{
  for (auto *r : reqs)
    if (r->kind == CK_ENUM && r->edecl)
      {
	TypeCtx ctx;
	ctx.mod = r->mod;
	ctx.file = r->file;
	r->enum_type = lookup_type_name ("", r->edecl->name, ctx, r->loc,
					 true);
	if (r->enum_type && r->enum_type->kind != TK_ENUM)
	  r->enum_type = nullptr;
      }
}

/* Compile the helper program: the requests listed in the request file,
   the code they reach and a main() that runs them.  */

void
ctfe_emit_child (Module *m)
{
  read_request_file (v_ctfe_file);
  if (seen_error ())
    return;
  find_enum_types ();
  std::vector<std::pair<CtfeReq *, tree> > fns;
  for (auto *r : reqs)
    if (r->in_subset)
      fns.push_back (std::make_pair (r, emit_request_fn (r)));
  emit_pending ();
  /* The constants that the code uses, and those they use: the module
     initialization of the helper initializes only these.  */
  std::set<ConstInfo *> scanned;
  bool changed = true;
  while (changed && !seen_error ())
    {
      changed = false;
      for (auto &kv : m->consts)
	if (kv.second->used && !scanned.count (kv.second))
	  {
	    scanned.insert (kv.second);
	    resolve_const (kv.second);
	    changed = true;
	  }
      emit_pending ();
    }
  if (seen_error ())
    return;
  lower_module_init (m);
  emit_pending ();

  /* main.  */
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
		   build_int_cst (integer_type_node, flag_v_gc_mode)), &body);
  append_to_statement_list_force (build_module_init_call (m), &body);
  for (auto &rf : fns)
    {
      append_to_statement_list_force
	(build_call_n (rt ("__v_ctfe_req"), 1, isize_cst (rf.first->index)),
	 &body);
      append_to_statement_list_force (build_call_n (rf.second, 0), &body);
      append_to_statement_list_force
	(build_call_n (rt ("__v_ctfe_done"), 1, isize_cst (rf.first->index)),
	 &body);
    }
  append_to_statement_list_force (build_call_n (rt ("__v_ctfe_finish"), 0),
				  &body);
  tree res = DECL_RESULT (fndecl);
  append_to_statement_list_force
    (build1 (RETURN_EXPR, void_type_node,
	     build2 (MODIFY_EXPR, integer_type_node, res,
		     integer_zero_node)), &body);
  std::vector<tree> vars;
  finish_function (fndecl, body, vars);
  emit_pending ();
}

/* ---------------------------------------------------------------------
   Running helper programs.  */

static void
read_request_file (const char *path)
{
  std::string text;
  if (!read_file (path, text))
    {
      error ("cannot read the compile-time evaluation request file %qs",
	     path);
      return;
    }
  Reader rd (text);
  while (!rd.at_end () && !rd.bad)
    {
      std::string w = rd.word ();
      long long idx = rd.num ();
      if (idx < 0 || idx >= (long long) reqs.size ())
	{
	  error ("compile-time evaluation request %lld does not exist: the "
		 "module changed", idx);
	  return;
	}
      if (w == "Q")
	reqs[idx]->in_subset = true;
      else if (w == "K")
	reqs[idx]->val = rd.value ();
      else
	rd.bad = true;
    }
  if (rd.bad)
    error ("malformed compile-time evaluation request file %qs", path);
}

/* Split COLLECT_GCC_OPTIONS ('-a' 'b' ...) into words.  */

static std::vector<std::string>
split_options (const char *s)
{
  std::vector<std::string> out;
  if (!s)
    return out;
  std::string cur;
  bool in_word = false;
  for (const char *p = s; *p; p++)
    {
      if (*p == '\'')
	{
	  in_word = true;
	  for (p++; *p && *p != '\''; p++)
	    cur += *p;
	  if (!*p)
	    break;
	  /* '\'' continues the word.  */
	  if (p[1] == '\\' && p[2] == '\'' && p[3] == '\'')
	    {
	      cur += '\'';
	      p += 2;
	    }
	  continue;
	}
      if (*p == ' ')
	{
	  if (in_word)
	    out.push_back (cur);
	  cur.clear ();
	  in_word = false;
	  continue;
	}
      cur += *p;
      in_word = true;
    }
  if (in_word)
    out.push_back (cur);
  return out;
}

static bool
starts (const std::string &s, const char *p)
{
  return s.compare (0, strlen (p), p) == 0;
}

/* The driver options a helper program is built with: where to find the
   run-time library and the modules, the V options that change what the
   code means, and the target options, among them -fcf-protection, which
   systems that enforce it, as OpenBSD does, need in every program.  */

static std::vector<std::string>
helper_options (bool for_dep)
{
  std::vector<std::string> in = split_options (getenv ("COLLECT_GCC_OPTIONS"));
  std::vector<std::string> out;
  for (size_t i = 0; i < in.size (); i++)
    {
      const std::string &o = in[i];
      bool sep = o == "-B" || o == "-L" || o == "-I" || o == "-D"
		 || o == "-isystem" || o == "-iprefix";
      std::string full = o;
      if (sep && i + 1 < in.size ())
	full += in[++i];
      if (starts (full, "-Dvmodule_path="))
	{
	  if (!for_dep)
	    out.push_back (full);
	  continue;
	}
      if (starts (full, "-B") || starts (full, "-L") || starts (full, "-I")
	  || starts (full, "-D") || starts (full, "-isystem")
	  || starts (full, "-iprefix") || starts (full, "-fv-gc=")
	  || starts (full, "-fv-ctfe-time-limit=")
	  || full == "-fbounds-check" || full == "-fno-bounds-check"
	  || full == "-fassert" || full == "-fno-assert"
	  || (full == "-fv-test" && !for_dep)
	  || full == "-nostdinc" || full == "-nolibv"
	  || full == "-fv-issue-compatible"
	  || full == "-fv-unscoped-globals"
	  || full == "-fno-v-unscoped-globals" || full == "-fv-import-cycles"
	  || full == "-static-libv" || full == "-shared-libv"
	  || starts (full, "-m") || starts (full, "--sysroot")
	  || starts (full, "-fcf-protection")
	  || starts (full, "-fexceptions") || starts (full, "-fno-exceptions"))
	out.push_back (full);
    }
  out.push_back ("-O0");
  out.push_back ("-w");
  out.push_back ("-fno-v-main");
  return out;
}

/* What the helper program wrote as it stopped, ERRS, without its process and
   its stack, which say nothing about the program being compiled.  */

static std::string
what_stopped (const std::string &errs)
{
  std::string e = errs.substr (0, errs.find ("\n    pid: "));
  while (!e.empty () && (e.back () == '\n' || e.back () == ' '))
    e.pop_back ();
  return e;
}

struct HelperRun
{
  std::string stderr_text;
  bool built = false;
};

static bool
run_cmd (const std::vector<std::string> &args, std::string &errs,
	 int *status, const char **errmsg, int *err)
{
  std::vector<const char *> argv;
  for (auto &a : args)
    argv.push_back (a.c_str ());
  argv.push_back (nullptr);
  char *errfile = make_temp_file (".err");
  *errmsg = pex_one (PEX_LAST | PEX_SEARCH | PEX_STDERR_TO_STDOUT, argv[0],
		     const_cast<char *const *> (argv.data ()), "gvc", errfile,
		     NULL, status, err);
  read_file (errfile, errs);
  unlink (errfile);
  free (errfile);
  return *errmsg == nullptr;
}

/* The source files of module M.  */

static std::vector<std::string>
module_files (Module *m)
{
  std::vector<std::string> v;
  for (auto *fu : m->files)
    v.push_back (fu->path);
  return v;
}

static std::vector<std::string> dep_objects;
static std::vector<std::string> temp_files;
static bool deps_built, deps_ok;

/* Compile the imported modules that are not in the run-time library.  */

static bool
build_deps (Module *m, const char *gcc, location_t loc)
{
  if (deps_built)
    return deps_ok;
  deps_built = true;
  deps_ok = true;
  std::vector<std::string> base = helper_options (true);
  std::string root = m->dir;
  for (auto *d : comp.module_order)
    {
      if (d == m || module_in_libv (d) || d == comp.builtin)
	continue;
      char *obj = make_temp_file (".o");
      temp_files.push_back (obj);
      std::vector<std::string> args;
      args.push_back (gcc);
      args.insert (args.end (), base.begin (), base.end ());
      args.push_back ("-c");
      args.push_back ("-fv-ctfe-dep");
      args.push_back ("-Dvmodule_path=" + d->path);
      args.push_back ("-I" + root);
      for (auto &f : module_files (d))
	args.push_back (f);
      args.push_back ("-o");
      args.push_back (obj);
      std::string errs;
      int status = 0, err = 0;
      const char *msg = nullptr;
      if (!run_cmd (args, errs, &status, &msg, &err) || status != 0)
	{
	  fputs (errs.c_str (), stderr);
	  error_at (loc, "cannot compile module %qs for compile-time "
			 "evaluation", d->path.c_str ());
	  if (msg)
	    inform (loc, "%s: %s", msg, xstrerror (err));
	  free (obj);
	  deps_ok = false;
	  return false;
	}
      dep_objects.push_back (obj);
      free (obj);
    }
  return true;
}

/* Evaluate the requests SUBSET with one helper program.  With REPORT,
   failures are diagnosed; otherwise a failure to build the helper just
   returns false.  */

static bool
evaluate (Module *m, const std::vector<CtfeReq *> &subset, bool report)
{
  const char *gcc = getenv ("COLLECT_GCC");
  location_t loc = subset[0]->loc;
  if (!gcc)
    {
      error_at (loc, "compile-time evaluation needs the %<gvc%> driver");
      return false;
    }
  if (!build_deps (m, gcc, loc))
    return false;

  /* The request file.  */
  std::string text;
  for (auto *r : subset)
    text += "Q " + std::to_string (r->index) + "\n";
  for (auto *r : reqs)
    if (r->val)
      {
	text += "K " + std::to_string (r->index) + " ";
	write_value (text, r->val);
	text += "\n";
      }
  char *reqfile = make_temp_file (".ctfe");
  char *exe = make_temp_file (".exe");
  char *outfile = make_temp_file (".out");
  FILE *f = fopen (reqfile, "wb");
  if (f)
    {
      fwrite (text.data (), 1, text.size (), f);
      fclose (f);
    }

  bool ok = false;
  std::vector<std::string> args;
  args.push_back (gcc);
  std::vector<std::string> base = helper_options (false);
  args.insert (args.end (), base.begin (), base.end ());
  args.push_back (std::string ("-fv-ctfe=") + reqfile);
  for (auto &p : module_files (m))
    args.push_back (p);
  for (auto &o : dep_objects)
    args.push_back (o);
  args.push_back ("-o");
  args.push_back (exe);
  std::string errs;
  int status = 0, err = 0;
  const char *msg = nullptr;
  if (!run_cmd (args, errs, &status, &msg, &err) || status != 0)
    {
      if (report)
	{
	  fputs (errs.c_str (), stderr);
	  error_at (loc, "compile-time evaluation failed: the code that it "
			 "runs does not compile");
	  if (msg)
	    inform (loc, "%s: %s", msg, xstrerror (err));
	  for (auto *r : subset)
	    r->failed = true;
	}
      goto done;
    }

  {
    std::vector<std::string> run;
    run.push_back (exe);
    std::string var = std::string ("V_CTFE_OUT=") + outfile;
    putenv (xstrdup (var.c_str ()));
    char cpu[64];
    snprintf (cpu, sizeof cpu, "V_CTFE_CPU=%d", ctfe_cpu_limit);
    putenv (xstrdup (cpu));
    errs.clear ();
    bool ran = run_cmd (run, errs, &status, &msg, &err);
    std::string out;
    read_file (outfile, out);
    if (!ran)
      {
	error_at (loc, "cannot run the compile-time evaluation helper "
		       "program: %s: %s", msg, xstrerror (err));
	inform (loc, "compile-time evaluation needs a compiler that "
		     "generates code for the machine it runs on");
	for (auto *r : subset)
	  r->failed = true;
	goto done;
      }
    Reader rd (out);
    CtfeReq *cur = nullptr;
    bool reached = false;
    while (!rd.at_end () && !rd.bad)
      {
	std::string w = rd.word ();
	if (w == "R")
	  {
	    reached = true;
	    long long idx = rd.num ();
	    cur = idx >= 0 && idx < (long long) reqs.size () ? reqs[idx]
							     : nullptr;
	    /* A value that cannot be embedded: F follows.  */
	    rd.skip ();
	    if (rd.p < out.size () && out[rd.p] == 'F')
	      continue;
	    if (cur && cur->kind != CK_STMT)
	      cur->val = rd.value ();
	    else if (cur)
	      {
		delete rd.value ();
		cur->val = new CtfeVal ();
	      }
	  }
	else if (w == "E")
	  {
	    rd.num ();
	    cur = nullptr;
	  }
	else if (w == "F")
	  {
	    long long n = rd.num ();
	    if (rd.p < out.size () && out[rd.p] == ' ')
	      rd.p++;
	    std::string why = out.substr (rd.p, n);
	    rd.p += n;
	    if (cur)
	      {
		error_at (cur->loc, "compile-time evaluation failed: %s",
			  why.c_str ());
		cur->failed = true;
		cur->val = nullptr;
	      }
	    cur = nullptr;
	  }
	else
	  rd.bad = true;
      }
    if (rd.bad && !cur)
      error_at (loc, "internal error: malformed compile-time evaluation "
		     "output");
    if (cur)
      {
	/* It panicked, failed an assertion, or the like.  */
	cur->val = nullptr;
	cur->failed = true;
	std::string e = what_stopped (errs);
	error_at (cur->loc, "compile-time evaluation failed");
	if (!e.empty ())
	  inform (cur->loc, "the evaluation stopped with:\n%s", e.c_str ());
	else if (WIFSIGNALED (status) && (WTERMSIG (status) == SIGXCPU
					   || WTERMSIG (status) == SIGKILL))
	  inform (cur->loc, "the evaluation did not finish in %d seconds; "
			    "%<-fv-ctfe-time-limit=%> sets the limit",
		  ctfe_cpu_limit);
	else if (WIFSIGNALED (status))
	  inform (cur->loc, "the evaluation was stopped by signal %d",
		  WTERMSIG (status));
      }
    if (!reached)
      {
	/* The program stopped before evaluating anything: in the
	   initialization of the constants.  */
	std::string e = what_stopped (errs);
	error_at (loc, "compile-time evaluation failed");
	if (!e.empty ())
	  inform (loc, "the evaluation stopped with:\n%s", e.c_str ());
	for (auto *r : subset)
	  r->failed = true;
	goto done;
      }
    /* The requests after one that failed did not run: the caller runs
       them again.  */
    ok = true;
  }

 done:
  unlink (reqfile);
  unlink (exe);
  unlink (outfile);
  free (reqfile);
  free (exe);
  free (outfile);
  return ok;
}

/* Evaluate the requests of module M that need running code.  */

void
ctfe_run (Module *m)
{
  find_enum_types ();
  std::vector<CtfeReq *> todo;
  for (auto *r : reqs)
    if (r->child && !r->val)
      todo.push_back (r);
  if (todo.empty () || seen_error ())
    return;
  bool single = false;
  for (;;)
    {
      std::vector<CtfeReq *> rem;
      for (auto *r : todo)
	if (!r->val && !r->failed)
	  rem.push_back (r);
      if (rem.empty ())
	break;
      if (!single)
	{
	  if (evaluate (m, rem, rem.size () == 1))
	    continue;
	  if (rem.size () == 1)
	    break;
	  /* The helper program does not compile: one request at a time,
	     so that the values of the earlier requests can be used by the
	     code of the later ones (to size its arrays...).  */
	  single = true;
	  continue;
	}
      /* The first one whose code compiles with the values known so far, as
	 the values of enums may be used before they are declared.  */
      bool any = false;
      for (size_t i = 0; i < rem.size () && !any; i++)
	if (evaluate (m, std::vector<CtfeReq *> (1, rem[i]), false))
	  {
	    any = true;
	    if (!rem[i]->val)
	      rem[i]->failed = true;
	  }
      if (!any)
	{
	  evaluate (m, std::vector<CtfeReq *> (1, rem[0]), true);
	  rem[0]->failed = true;
	}
    }
  /* Requests not evaluated because of an earlier error.  */
  for (auto *r : todo)
    if (!r->val)
      r->failed = true;
  for (auto &o : temp_files)
    unlink (o.c_str ());
}

} // namespace vfe
