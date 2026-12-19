/* v-typefn.cc -- Compile-time functions that return types.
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

/* An `@[comptime]` function of V may return a type, which `$comptime(f())`
   then names where a declaration needs one.  Types are needed before any
   code can be compiled, so that unlike other compile-time code (see
   v-ctfe.cc), these functions, and what they call, are interpreted here:
   integers, bools, strings and arrays of them, types, and the structs that
   `$struct()` builds field by field.  */

#include "v-system.h"
#include "v-lower.h"

namespace vfe {

namespace {

struct TypeFnVal;

/* What `$struct()` gives: the fields added so far.  */

struct StructBuilder
{
  std::vector<std::pair<std::string, VType *> > fields;
};

struct TypeFnVal
{
  enum Kind { NONE, INT, BOOL, STR, TYPE, ARRAY, BUILDER } kind = NONE;
  HOST_WIDE_INT i = 0;
  std::string s;
  VType *t = nullptr;
  std::vector<TypeFnVal> a;
  StructBuilder *b = nullptr;

  TypeFnVal () {}
  explicit TypeFnVal (VType *type) : kind (TYPE), t (type) {}
  static TypeFnVal of_int (HOST_WIDE_INT v)
  {
    TypeFnVal r;
    r.kind = INT;
    r.i = v;
    return r;
  }
  static TypeFnVal of_bool (bool v)
  {
    TypeFnVal r;
    r.kind = BOOL;
    r.i = v;
    return r;
  }
  static TypeFnVal of_str (const std::string &v)
  {
    TypeFnVal r;
    r.kind = STR;
    r.s = v;
    return r;
  }
};

/* Where code runs: its module and file, its type parameters, and its
   variables.  */

struct Env
{
  Module *mod = nullptr;
  FileUnit *file = nullptr;
  std::map<std::string, VType *> subst;
  std::vector<std::map<std::string, TypeFnVal> > scopes;

  TypeFnVal *lookup (const std::string &n)
  {
    for (size_t i = scopes.size (); i-- > 0;)
      {
	auto it = scopes[i].find (n);
	if (it != scopes[i].end ())
	  return &it->second;
      }
    return nullptr;
  }

  TypeCtx ctx () const
  {
    TypeCtx c;
    c.mod = mod;
    c.file = file;
    c.subst = &subst;
    return c;
  }
};

enum Flow { NEXT, RETURN, BREAK, CONTINUE };

class Interp
{
public:
  /* The message of the first failure and where it was.  */
  std::string why;
  location_t where = UNKNOWN_LOCATION;

  TypeFnVal expr (Env &env, Expr *e);
  bool failed () const { return !why.empty (); }
  TypeFnVal fail (location_t loc, const std::string &msg)
  {
    if (why.empty ())
      {
	why = msg;
	where = loc;
      }
    return TypeFnVal ();
  }
  /* The type that V is, for E.  */
  VType *type_of (const TypeFnVal &v, location_t loc);

private:
  int depth = 0;
  long steps = 0;

  bool tick (location_t loc)
  {
    /* The budget of compile-time evaluation that V's documentation has.  */
    if (++steps > 1000000)
      fail (loc, "the evaluation did not finish in 1000000 steps");
    return !failed ();
  }
  Flow block (Env &env, Block *b, TypeFnVal &ret, TypeFnVal *last = nullptr);
  Flow stmt (Env &env, Stmt *s, TypeFnVal &ret, TypeFnVal *last);
  TypeFnVal call (Env &env, Expr *e);
  TypeFnVal run (Env &env, Module *m, FnDecl *fd, Expr *e);
  TypeFnVal infix (location_t loc, TokKind op, const TypeFnVal &a,
		   const TypeFnVal &b);
  bool truth (Env &env, Expr *e);
  bool equal (location_t loc, const TypeFnVal &a, const TypeFnVal &b);
  TypeFnVal *place (Env &env, Expr *e);
  bool assign (Env &env, Expr *lhs, TokKind op, const TypeFnVal &v);
  std::string text (location_t loc, const TypeFnVal &v);
  /* The value of the branch of an `if' or a `match' that runs, and its
     flow in FLOW, for statements; null blocks run nothing.  */
  TypeFnVal branch (Env &env, Block *b, location_t loc, Flow *flow,
		    TypeFnVal *ret);
  TypeFnVal if_expr (Env &env, Expr *e, Flow *flow, TypeFnVal *ret);
  TypeFnVal match_expr (Env &env, Expr *e, Flow *flow, TypeFnVal *ret);
  VType *anon (Env &env, TypeRef *t);
};

VType *
Interp::type_of (const TypeFnVal &v, location_t loc)
{
  if (failed ())
    return nullptr;
  if (v.kind == TypeFnVal::TYPE)
    return v.t;
  if (v.kind == TypeFnVal::BUILDER)
    return anon_struct_of (v.b->fields, false);
  fail (loc, "expected a type in this annotation");
  return nullptr;
}

bool
Interp::truth (Env &env, Expr *e)
{
  TypeFnVal v = expr (env, e);
  if (!failed () && v.kind != TypeFnVal::BOOL)
    fail (e->loc, "the condition is no bool");
  return !failed () && v.i;
}

bool
Interp::equal (location_t loc, const TypeFnVal &a, const TypeFnVal &b)
{
  if (a.kind != b.kind)
    {
      fail (loc, "values of different types are compared");
      return false;
    }
  switch (a.kind)
    {
    case TypeFnVal::INT:
    case TypeFnVal::BOOL:
      return a.i == b.i;
    case TypeFnVal::STR:
      return a.s == b.s;
    case TypeFnVal::TYPE:
      return unalias (a.t) == unalias (b.t);
    case TypeFnVal::ARRAY:
      if (a.a.size () != b.a.size ())
	return false;
      for (size_t k = 0; k < a.a.size (); k++)
	if (!equal (loc, a.a[k], b.a[k]))
	  return false;
      return true;
    default:
      fail (loc, "these values cannot be compared");
      return false;
    }
}

std::string
Interp::text (location_t loc, const TypeFnVal &v)
{
  switch (v.kind)
    {
    case TypeFnVal::INT:
      return std::to_string ((long long) v.i);
    case TypeFnVal::BOOL:
      return v.i ? "true" : "false";
    case TypeFnVal::STR:
      return v.s;
    default:
      fail (loc, "this value has no string in a function that returns a type");
      return "";
    }
}

TypeFnVal
Interp::infix (location_t loc, TokKind op, const TypeFnVal &a,
	       const TypeFnVal &b)
{
  if (failed ())
    return TypeFnVal ();
  if (op == T_EQ || op == T_NE)
    return TypeFnVal::of_bool (equal (loc, a, b) == (op == T_EQ));
  if (a.kind == TypeFnVal::STR && b.kind == TypeFnVal::STR)
    switch (op)
      {
      case T_PLUS: return TypeFnVal::of_str (a.s + b.s);
      case T_LT: return TypeFnVal::of_bool (a.s < b.s);
      case T_GT: return TypeFnVal::of_bool (a.s > b.s);
      case T_LE: return TypeFnVal::of_bool (a.s <= b.s);
      case T_GE: return TypeFnVal::of_bool (a.s >= b.s);
      default: break;
      }
  if (a.kind == TypeFnVal::INT && b.kind == TypeFnVal::INT)
    {
      unsigned HOST_WIDE_INT x = a.i, y = b.i;
      switch (op)
	{
	case T_PLUS: return TypeFnVal::of_int (x + y);
	case T_MINUS: return TypeFnVal::of_int (x - y);
	case T_STAR: return TypeFnVal::of_int (x * y);
	case T_SLASH:
	case T_PERCENT:
	  if (b.i == 0)
	    return fail (loc, "division by zero");
	  if (b.i == -1)
	    return TypeFnVal::of_int (op == T_SLASH ? 0 - x : 0);
	  return TypeFnVal::of_int (op == T_SLASH ? a.i / b.i : a.i % b.i);
	case T_AMP: return TypeFnVal::of_int (x & y);
	case T_PIPE: return TypeFnVal::of_int (x | y);
	case T_CARET: return TypeFnVal::of_int (x ^ y);
	case T_SHL: return TypeFnVal::of_int (y < 64 ? x << y : 0);
	case T_SHR:
	  return TypeFnVal::of_int (y < 64 ? a.i >> y : a.i < 0 ? -1 : 0);
	case T_LT: return TypeFnVal::of_bool (a.i < b.i);
	case T_GT: return TypeFnVal::of_bool (a.i > b.i);
	case T_LE: return TypeFnVal::of_bool (a.i <= b.i);
	case T_GE: return TypeFnVal::of_bool (a.i >= b.i);
	default: break;
	}
    }
  return fail (loc, std::string ("the operator `") + tok_kind_name (op)
		    + "` is not available for these values in a function that "
		      "returns a type");
}

/* The type that T, a `struct { ... }', declares where ENV is.  */

VType *
Interp::anon (Env &env, TypeRef *t)
{
  TypeCtx ctx = env.ctx ();
  bool saved = anon_type_params_ok;
  anon_type_params_ok = true;
  VType *r = resolve_type (t, ctx);
  anon_type_params_ok = saved;
  if (is_error (r))
    fail (t->loc, "expected a type in this annotation");
  return r;
}

TypeFnVal
Interp::branch (Env &env, Block *b, location_t loc, Flow *flow,
		TypeFnVal *ret)
{
  TypeFnVal last, r;
  Flow f = block (env, b, r, &last);
  if (flow)
    {
      *flow = f;
      if (f == RETURN)
	*ret = r;
    }
  else if (f != NEXT)
    return fail (loc, "a branch of a value leaves it");
  return last;
}

TypeFnVal
Interp::if_expr (Env &env, Expr *e, Flow *flow, TypeFnVal *ret)
{
  for (auto &br : e->ifs)
    {
      bool c = true;
      if (br.is_guard)
	return fail (br.loc, "an `if` guard is not available in a function "
			     "that returns a type");
      if (br.cond && e->is_comptime)
	{
	  FnCtx fc;
	  fc.mod = env.mod;
	  fc.file = env.file;
	  fc.subst = env.subst;
	  fc.discard = true;
	  fc.push_scope ();
	  fc.push_stmts ();
	  c = eval_comptime_cond (fc, br.cond);
	  fc.pop_stmts ();
	}
      else if (br.cond)
	c = truth (env, br.cond);
      if (failed ())
	return TypeFnVal ();
      if (c)
	return branch (env, br.body, br.loc, flow, ret);
    }
  return TypeFnVal ();
}

TypeFnVal
Interp::match_expr (Env &env, Expr *e, Flow *flow, TypeFnVal *ret)
{
  TypeFnVal v = expr (env, e->a);
  for (auto &br : e->matches)
    {
      bool hit = br.is_else;
      for (Expr *p : br.patterns)
	{
	  if (hit || failed ())
	    break;
	  if (p->kind == E_RANGE)
	    {
	      TypeFnVal lo = expr (env, p->a), hi = expr (env, p->b);
	      if (failed ())
		break;
	      if (lo.kind != TypeFnVal::INT || hi.kind != TypeFnVal::INT
		  || v.kind != TypeFnVal::INT)
		return fail (p->loc, "this range is not available in a "
				     "function that returns a type");
	      hit = v.i >= lo.i && (p->flag ? v.i <= hi.i : v.i < hi.i);
	    }
	  else
	    {
	      TypeFnVal pv = expr (env, p);
	      hit = !failed () && equal (p->loc, v, pv);
	    }
	}
      if (failed ())
	return TypeFnVal ();
      if (hit)
	return branch (env, br.body, br.loc, flow, ret);
    }
  return TypeFnVal ();
}

/* The call E, in ENV, of the function FD of module M.  */

TypeFnVal
Interp::run (Env &env, Module *m, FnDecl *fd, Expr *e)
{
  if (!fd->body || fd->is_c || fd->is_method)
    return fail (e->loc, "`" + fd->name + "` cannot run while compiling");
  if (m != env.mod && !fd->is_pub)
    return fail (e->loc, "function `" + fd->name + "` is private");
  Env in;
  in.mod = m;
  in.file = fd->file;
  const std::vector<TypeRef *> &targs = !e->targs.empty () ? e->targs
					 : e->a->targs;
  if (targs.size () != fd->generic_params.size ())
    return fail (e->loc, "`" + fd->name + "` needs "
			 + std::to_string (fd->generic_params.size ())
			 + " type arguments");
  TypeCtx ctx = env.ctx ();
  for (size_t i = 0; i < targs.size (); i++)
    {
      VType *t = resolve_type (targs[i], ctx);
      if (is_error (t))
	return fail (e->loc, "a type argument names no type");
      in.subst[fd->generic_params[i]] = t;
    }
  if (e->args.size () != fd->sig.params.size ())
    return fail (e->loc, "`" + fd->name + "` expects "
			 + std::to_string (fd->sig.params.size ())
			 + " arguments, but got "
			 + std::to_string (e->args.size ()));
  in.scopes.emplace_back ();
  for (size_t i = 0; i < e->args.size (); i++)
    {
      const Param &p = fd->sig.params[i];
      if (p.is_mut || p.is_variadic || p.is_shared)
	return fail (e->loc, "this parameter is not available in a function "
			     "that returns a type");
      TypeFnVal v = expr (env, e->args[i]);
      if (failed ())
	return TypeFnVal ();
      in.scopes.back ()[p.name] = v;
    }
  if (depth >= 64)
    return fail (e->loc, "calls are nested more than 64 deep");
  depth++;
  TypeFnVal ret;
  Flow f = block (in, fd->body, ret);
  depth--;
  if (failed ())
    return TypeFnVal ();
  if (fd->sig.ret && f != RETURN)
    return fail (fd->body->end_loc, "`" + fd->name + "` ends without a value");
  /* A function that returns a type returns one, also of a struct that it
     builds.  */
  if (fd->sig.ret && fd->sig.ret->kind == TR_TYPE)
    {
      VType *t = type_of (ret, e->loc);
      return t ? TypeFnVal (t) : TypeFnVal ();
    }
  return ret;
}

TypeFnVal
Interp::call (Env &env, Expr *e)
{
  Expr *f = strip_parens (e->a);
  if (f->kind == E_IDENT)
    {
      if (env.lookup (f->name))
	return fail (e->loc, "function values are not available in a function "
			     "that returns a type");
      if (f->name == "panic" && e->args.size () == 1)
	{
	  TypeFnVal v = expr (env, e->args[0]);
	  return fail (e->loc, text (e->loc, v));
	}
      auto it = env.mod->type_fns.find (f->name);
      if (it != env.mod->type_fns.end ())
	return run (env, env.mod, it->second, e);
      auto jt = env.mod->fns.find (f->name);
      if (jt != env.mod->fns.end () && jt->second->decl)
	return run (env, env.mod, jt->second->decl, e);
      FileScope &fs = file_scope (env.file);
      auto st = fs.symbols.find (f->name);
      if (st != fs.symbols.end ())
	{
	  Module *m = st->second.first;
	  auto tt = m->type_fns.find (st->second.second);
	  if (tt != m->type_fns.end ())
	    return run (env, m, tt->second, e);
	  auto ft = m->fns.find (st->second.second);
	  if (ft != m->fns.end () && ft->second->decl)
	    return run (env, m, ft->second->decl, e);
	}
      /* A conversion of an integer.  */
      TypeCtx ctx = env.ctx ();
      VType *t = lookup_type_name ("", f->name, ctx, e->loc, true);
      if (t && unalias (t)->kind == TK_INT && e->args.size () == 1)
	{
	  TypeFnVal v = expr (env, e->args[0]);
	  if (failed ())
	    return v;
	  if (v.kind != TypeFnVal::INT)
	    return fail (e->loc, "only an integer converts to `" + t->name
				 + "` in a function that returns a type");
	  int bits = unalias (t)->bits;
	  if (bits > 0 && bits < 64)
	    v.i = unalias (t)->is_signed ? sext_hwi (v.i, bits)
		  : (HOST_WIDE_INT) zext_hwi (v.i, bits);
	  return v;
	}
      return fail (e->loc, "`" + f->name + "` cannot run while compiling");
    }
  if (f->kind == E_SELECTOR && f->a)
    {
      Expr *o = strip_parens (f->a);
      if (o->kind == E_IDENT && !env.lookup (o->name))
	{
	  FileScope &fs = file_scope (env.file);
	  auto it = fs.aliases.find (o->name);
	  if (it != fs.aliases.end ())
	    {
	      Module *m = it->second;
	      auto tt = m->type_fns.find (f->name);
	      if (tt != m->type_fns.end ())
		return run (env, m, tt->second, e);
	      auto ft = m->fns.find (f->name);
	      if (ft != m->fns.end () && ft->second->decl)
		return run (env, m, ft->second->decl, e);
	      return fail (e->loc, "unknown function `" + o->name + "." + f->name
				   + "`");
	    }
	}
      TypeFnVal v = expr (env, o);
      if (failed ())
	return v;
      if (v.kind == TypeFnVal::BUILDER && f->name == "add_field"
	  && e->args.size () == 2)
	{
	  TypeFnVal n = expr (env, e->args[0]);
	  TypeFnVal tv = expr (env, e->args[1]);
	  VType *t = type_of (tv, e->args[1]->loc);
	  if (failed ())
	    return v;
	  bool ok = n.kind == TypeFnVal::STR && !n.s.empty ()
		    && (ISLOWER (n.s[0]) || n.s[0] == '_');
	  for (char c : n.s)
	    ok &= ISLOWER (c) || ISDIGIT (c) || c == '_';
	  if (!ok)
	    return fail (e->args[0]->loc, "invalid field name `" + n.s + "`");
	  for (auto &fd : v.b->fields)
	    if (fd.first == n.s)
	      return fail (e->args[0]->loc, "duplicate field `" + n.s + "`");
	  v.b->fields.push_back (std::make_pair (n.s, t));
	  return TypeFnVal ();
	}
      if (f->name == "str" && e->args.empty ())
	return TypeFnVal::of_str (text (e->loc, v));
      if (v.kind == TypeFnVal::ARRAY && f->name == "clone"
	  && e->args.empty ())
	return v;
      if (v.kind == TypeFnVal::STR && e->args.size () == 1
	  && (f->name == "contains" || f->name == "starts_with"
	      || f->name == "ends_with"))
	{
	  TypeFnVal w = expr (env, e->args[0]);
	  if (failed ())
	    return w;
	  if (w.kind == TypeFnVal::STR)
	    return TypeFnVal::of_bool
	      (f->name == "contains" ? v.s.find (w.s) != std::string::npos
	       : f->name == "starts_with" ? v.s.compare (0, w.s.size (), w.s)
					    == 0
	       : v.s.size () >= w.s.size ()
		 && v.s.compare (v.s.size () - w.s.size (), w.s.size (), w.s)
		    == 0);
	}
      return fail (e->loc, "the method `" + f->name + "` is not available in a "
			   "function that returns a type");
    }
  return fail (e->loc, "this call is not available in a function that returns "
		       "a type");
}

TypeFnVal
Interp::expr (Env &env, Expr *e)
{
  if (!e || !tick (e->loc))
    return TypeFnVal ();
  switch (e->kind)
    {
    case E_PAREN:
      return expr (env, e->a);
    case E_INT:
    case E_CHAR:
      {
	bool ok = true;
	TypeCtx ctx = env.ctx ();
	long long v = const_int_value (e, ctx, &ok);
	return ok ? TypeFnVal::of_int (v)
	       : fail (e->loc, "this literal is not available in a function "
			       "that returns a type");
      }
    case E_BOOL:
      return TypeFnVal::of_bool (e->flag);
    case E_STRING:
      return TypeFnVal::of_str (e->name);
    case E_INTERP:
      {
	std::string s;
	for (size_t i = 0; i < e->names.size (); i++)
	  {
	    s += e->names[i];
	    if (i >= e->args.size ())
	      continue;
	    if (i < e->fmts.size () && !e->fmts[i].empty ())
	      return fail (e->args[i]->loc, "formats are not available in a "
					    "function that returns a type");
	    s += text (e->args[i]->loc, expr (env, e->args[i]));
	  }
	return TypeFnVal::of_str (s);
      }
    case E_IDENT:
      {
	if (TypeFnVal *v = env.lookup (e->name))
	  return *v;
	TypeCtx ctx = env.ctx ();
	if (VType *t = lookup_type_name ("", e->name, ctx, e->loc, true))
	  if (!is_error (t))
	    return TypeFnVal (t);
	ConstInfo *c = find_const (env.mod, e->name);
	if (c && c->decl && c->decl->value)
	  {
	    if (++depth > 64)
	      return fail (e->loc, "constants depend on each other");
	    Env in;
	    in.mod = c->mod ? c->mod : env.mod;
	    in.file = c->decl->file;
	    TypeFnVal v = expr (in, c->decl->value);
	    depth--;
	    return v;
	  }
	return fail (e->loc, "`" + e->name + "` is not known while compiling");
      }
    case E_SELECTOR:
      {
	Expr *o = strip_parens (e->a);
	if (o->kind == E_IDENT && !env.lookup (o->name))
	  {
	    FileScope &fs = file_scope (env.file);
	    auto it = fs.aliases.find (o->name);
	    if (it != fs.aliases.end ())
	      {
		Module *m = it->second;
		auto tt = m->types.find (e->name);
		if (tt != m->types.end ())
		  {
		    if (tt->second->decl && !tt->second->decl->is_pub)
		      return fail (e->loc, "type `" + e->name + "` is private");
		    return TypeFnVal (tt->second);
		  }
		ConstInfo *c = find_const (m, e->name);
		if (c && c->decl && c->decl->value && c->decl->is_pub)
		  {
		    if (++depth > 64)
		      return fail (e->loc, "constants depend on each other");
		    Env in;
		    in.mod = m;
		    in.file = c->decl->file;
		    TypeFnVal v = expr (in, c->decl->value);
		    depth--;
		    return v;
		  }
		return fail (e->loc, "module `" + o->name + "` has no `"
				     + e->name + "` that is known while "
				       "compiling");
	      }
	  }
	TypeFnVal v = expr (env, o);
	if (failed ())
	  return v;
	if (e->name == "len" && v.kind == TypeFnVal::ARRAY)
	  return TypeFnVal::of_int (v.a.size ());
	if (e->name == "len" && v.kind == TypeFnVal::STR)
	  return TypeFnVal::of_int (v.s.size ());
	if (e->name == "name" && v.kind == TypeFnVal::TYPE)
	  return TypeFnVal::of_str (v.t->name);
	return fail (e->loc, "`" + e->name + "` is not available in a function "
			     "that returns a type");
      }
    case E_TYPEOF:
      {
	TypeRef *t = e->type;
	Expr *x = e->a ? strip_parens (e->a) : nullptr;
	if (!t && x && (x->kind == E_STRUCT_INIT || x->kind == E_ARRAY_INIT
			|| x->kind == E_MAP_LIT || x->kind == E_TYPE))
	  t = x->type;
	if (t)
	  {
	    VType *r = anon (env, t);
	    if (!failed ())
	      return TypeFnVal (r);
	    return fail (e->loc, "expected a type in this annotation");
	  }
	TypeFnVal v = expr (env, x);
	if (failed ())
	  return v;
	switch (v.kind)
	  {
	  case TypeFnVal::INT: return TypeFnVal (bt.int_);
	  case TypeFnVal::BOOL: return TypeFnVal (bt.bool_);
	  case TypeFnVal::STR: return TypeFnVal (bt.string);
	  default:
	    return fail (e->loc, "the type of this value is not available in a "
				 "function that returns a type");
	  }
      }
    case E_TYPE:
      /* As with the official compiler, only names, `typeof` and structs
	 without a name are types there.  */
      if (e->type && (e->type->kind == TR_ANON_STRUCT
		      || e->type->kind == TR_ANON_UNION) && e->type->anon)
	{
	  VType *t = anon (env, e->type);
	  return failed () ? TypeFnVal () : TypeFnVal (t);
	}
      return fail (e->loc, "expected a type in this annotation");
    case E_SIZEOF:
      {
	bool ok = true;
	TypeCtx ctx = env.ctx ();
	long long v = const_int_value (e, ctx, &ok);
	return ok ? TypeFnVal::of_int (v)
	       : fail (e->loc, "this size is not known while compiling");
      }
    case E_ARRAY_LIT:
      {
	TypeFnVal r;
	r.kind = TypeFnVal::ARRAY;
	for (Expr *x : e->args)
	  {
	    if (x->kind == E_SPREAD)
	      return fail (x->loc, "`...` is not available in a function that "
				   "returns a type");
	    r.a.push_back (expr (env, x));
	  }
	return r;
      }
    case E_ARRAY_INIT:
      {
	if (!e->names.empty () || !e->args.empty ())
	  return fail (e->loc, "this array is not available in a function that "
			       "returns a type");
	TypeFnVal r;
	r.kind = TypeFnVal::ARRAY;
	return r;
      }
    case E_INDEX:
      {
	TypeFnVal a = expr (env, e->a), i = expr (env, e->b);
	if (failed ())
	  return a;
	if (i.kind != TypeFnVal::INT
	    || (a.kind != TypeFnVal::ARRAY && a.kind != TypeFnVal::STR))
	  return fail (e->loc, "this index is not available in a function that "
			       "returns a type");
	HOST_WIDE_INT n = a.kind == TypeFnVal::ARRAY ? a.a.size () : a.s.size ();
	if (i.i < 0 || i.i >= n)
	  return fail (e->loc, "the index " + std::to_string ((long long) i.i)
			       + " is out of range");
	return a.kind == TypeFnVal::ARRAY ? a.a[i.i]
	       : TypeFnVal::of_int ((unsigned char) a.s[i.i]);
      }
    case E_PREFIX:
      {
	TypeFnVal v = expr (env, e->a);
	if (failed ())
	  return v;
	if (e->op == T_NOT && v.kind == TypeFnVal::BOOL)
	  return TypeFnVal::of_bool (!v.i);
	if (v.kind == TypeFnVal::INT)
	  switch (e->op)
	    {
	    case T_MINUS:
	      return TypeFnVal::of_int (0 - (unsigned HOST_WIDE_INT) v.i);
	    case T_PLUS: return v;
	    case T_TILDE: return TypeFnVal::of_int (~v.i);
	    default: break;
	    }
	return fail (e->loc, "pointer operations are not available at compile "
			     "time");
      }
    case E_INFIX:
      {
	if (e->op == T_AND || e->op == T_OR)
	  {
	    bool a = truth (env, e->a);
	    if (failed () || a == (e->op == T_OR))
	      return TypeFnVal::of_bool (a);
	    return TypeFnVal::of_bool (truth (env, e->b));
	  }
	TypeFnVal a = expr (env, e->a), b = expr (env, e->b);
	if (failed ())
	  return a;
	if (e->op == K_IN || e->op == T_NOT_IN)
	  {
	    if (b.kind != TypeFnVal::ARRAY)
	      return fail (e->loc, "`in` needs an array here");
	    bool in = false;
	    for (auto &x : b.a)
	      in = in || equal (e->loc, a, x);
	    return TypeFnVal::of_bool (in == (e->op == K_IN));
	  }
	return infix (e->loc, e->op, a, b);
      }
    case E_IF:
      return if_expr (env, e, nullptr, nullptr);
    case E_MATCH:
      return match_expr (env, e, nullptr, nullptr);
    case E_CALL:
      return call (env, e);
    case E_COMPTIME_CALL:
      if (e->name == "struct" && e->args.empty ())
	{
	  TypeFnVal r;
	  r.kind = TypeFnVal::BUILDER;
	  r.b = new StructBuilder ();
	  return r;
	}
      if (e->name == "comptime" && e->args.size () == 1)
	return expr (env, e->args[0]);
      break;
    default:
      break;
    }
  return fail (e->loc, "this expression is not available in a function that "
		       "returns a type");
}

/* The variable, or the element of one, that E names, to change.  */

TypeFnVal *
Interp::place (Env &env, Expr *e)
{
  e = strip_parens (e);
  if (e->kind == E_IDENT)
    {
      TypeFnVal *v = env.lookup (e->name);
      if (!v)
	fail (e->loc, "`" + e->name + "` is no variable of the function");
      return v;
    }
  if (e->kind == E_INDEX)
    {
      TypeFnVal *a = place (env, e->a);
      TypeFnVal i = expr (env, e->b);
      if (failed ())
	return nullptr;
      if (a->kind == TypeFnVal::ARRAY && i.kind == TypeFnVal::INT && i.i >= 0
	  && i.i < (HOST_WIDE_INT) a->a.size ())
	return &a->a[i.i];
    }
  fail (e->loc, "this place cannot change in a function that returns a type");
  return nullptr;
}

bool
Interp::assign (Env &env, Expr *lhs, TokKind op, const TypeFnVal &v)
{
  TypeFnVal *p = place (env, lhs);
  if (!p)
    return false;
  TokKind bin = T_EOF;
  switch (op)
    {
    case T_ASSIGN:
      if (p->kind != v.kind)
	{
	  fail (lhs->loc, "the value is of another type than the variable");
	  return false;
	}
      *p = v;
      return true;
    case T_PLUS_ASSIGN: bin = T_PLUS; break;
    case T_MINUS_ASSIGN: bin = T_MINUS; break;
    case T_STAR_ASSIGN: bin = T_STAR; break;
    case T_SLASH_ASSIGN: bin = T_SLASH; break;
    case T_PERCENT_ASSIGN: bin = T_PERCENT; break;
    case T_AMP_ASSIGN: bin = T_AMP; break;
    case T_PIPE_ASSIGN: bin = T_PIPE; break;
    case T_CARET_ASSIGN: bin = T_CARET; break;
    case T_SHL_ASSIGN: bin = T_SHL; break;
    case T_SHR_ASSIGN: bin = T_SHR; break;
    default:
      fail (lhs->loc, "this assignment is not available in a function that "
		      "returns a type");
      return false;
    }
  *p = infix (lhs->loc, bin, *p, v);
  return !failed ();
}

Flow
Interp::block (Env &env, Block *b, TypeFnVal &ret, TypeFnVal *last)
{
  if (!b)
    return NEXT;
  env.scopes.emplace_back ();
  Flow f = NEXT;
  for (Stmt *s : b->stmts)
    {
      if (last)
	*last = TypeFnVal ();
      f = stmt (env, s, ret, last);
      if (failed () || f != NEXT)
	break;
    }
  env.scopes.pop_back ();
  return f;
}

Flow
Interp::stmt (Env &env, Stmt *s, TypeFnVal &ret, TypeFnVal *last)
{
  if (!s || !tick (s->loc))
    return NEXT;
  switch (s->kind)
    {
    case S_EMPTY:
      return NEXT;
    case S_EXPR:
      {
	Expr *e = strip_parens (s->expr);
	if (e->kind == E_IF || e->kind == E_MATCH)
	  {
	    Flow f = NEXT;
	    TypeFnVal v = e->kind == E_IF ? if_expr (env, e, &f, &ret)
			  : match_expr (env, e, &f, &ret);
	    if (last)
	      *last = v;
	    return f;
	  }
	if (e->kind == E_POSTFIX && (e->op == T_INC || e->op == T_DEC))
	  {
	    assign (env, e->a, e->op == T_INC ? T_PLUS_ASSIGN : T_MINUS_ASSIGN,
		    TypeFnVal::of_int (1));
	    return NEXT;
	  }
	/* `a << x`.  */
	if (e->kind == E_INFIX && e->op == T_SHL)
	  if (Expr *l = strip_parens (e->a))
	    if (l->kind == E_IDENT && env.lookup (l->name)
		&& env.lookup (l->name)->kind == TypeFnVal::ARRAY)
	      {
		TypeFnVal v = expr (env, e->b);
		if (TypeFnVal *p = failed () ? nullptr : place (env, l))
		  {
		    if (v.kind == TypeFnVal::ARRAY)
		      p->a.insert (p->a.end (), v.a.begin (), v.a.end ());
		    else
		      p->a.push_back (v);
		  }
		return NEXT;
	      }
	TypeFnVal v = expr (env, e);
	if (last)
	  *last = v;
	return NEXT;
      }
    case S_DECL:
    case S_ASSIGN:
      {
	if (s->lhs.size () != s->rhs.size ())
	  break;
	std::vector<TypeFnVal> vs;
	for (Expr *r : s->rhs)
	  vs.push_back (expr (env, r));
	for (size_t i = 0; i < vs.size () && !failed (); i++)
	  if (s->kind == S_DECL)
	    {
	      if (s->lhs[i]->kind != E_IDENT)
		{
		  fail (s->loc, "this declaration is not available in a "
				"function that returns a type");
		  return NEXT;
		}
	      if (s->lhs[i]->name != "_")
		env.scopes.back ()[s->lhs[i]->name] = vs[i];
	    }
	  else
	    assign (env, s->lhs[i], s->op, vs[i]);
	return NEXT;
      }
    case S_RETURN:
      if (s->rhs.size () > 1)
	break;
      if (!s->rhs.empty ())
	ret = expr (env, s->rhs[0]);
      else if (s->expr)
	ret = expr (env, s->expr);
      return RETURN;
    case S_BREAK:
    case S_CONTINUE:
      if (!s->label.empty ())
	break;
      return s->kind == S_BREAK ? BREAK : CONTINUE;
    case S_BLOCK:
      return block (env, s->body, ret, last);
    case S_ASSERT:
      if (!truth (env, s->expr) && !failed ())
	fail (s->loc, "an assertion failed");
      return NEXT;
    case S_COMPTIME_IF:
      {
	Expr e;
	e.kind = E_IF;
	e.loc = s->loc;
	e.is_comptime = true;
	for (Stmt *c = s; c; c = c->else_stmt)
	  {
	    IfBranch br;
	    br.loc = c->loc;
	    br.body = c->body;
	    br.cond = c->kind == S_COMPTIME_IF ? c->expr : nullptr;
	    e.ifs.push_back (br);
	    if (c->kind != S_COMPTIME_IF)
	      break;
	  }
	Flow f = NEXT;
	TypeFnVal v = if_expr (env, &e, &f, &ret);
	if (last)
	  *last = v;
	return f;
      }
    case S_FOR:
    case S_FOR_COND:
      while (!failed () && (s->kind == S_FOR || truth (env, s->expr)))
	{
	  if (!tick (s->loc))
	    break;
	  Flow f = block (env, s->body, ret);
	  if (f == RETURN)
	    return f;
	  if (f == BREAK)
	    break;
	}
      return NEXT;
    case S_FOR_C:
      {
	env.scopes.emplace_back ();
	Flow out = NEXT;
	if (s->init)
	  stmt (env, s->init, ret, nullptr);
	while (!failed () && (!s->expr || truth (env, s->expr)))
	  {
	    if (!tick (s->loc))
	      break;
	    Flow f = block (env, s->body, ret);
	    if (f == RETURN)
	      out = f;
	    if (f == RETURN || f == BREAK)
	      break;
	    if (s->post)
	      stmt (env, s->post, ret, nullptr);
	  }
	env.scopes.pop_back ();
	return out;
      }
    case S_FOR_IN:
      {
	std::vector<TypeFnVal> items;
	HOST_WIDE_INT lo = 0, hi = 0;
	bool range = s->expr->kind == E_RANGE;
	if (range)
	  {
	    TypeFnVal a = expr (env, s->expr->a), b = expr (env, s->expr->b);
	    if (!failed () && (a.kind != TypeFnVal::INT
			       || b.kind != TypeFnVal::INT))
	      fail (s->loc, "this range is not available in a function that "
			    "returns a type");
	    lo = a.i;
	    hi = b.i;
	  }
	else
	  {
	    TypeFnVal a = expr (env, s->expr);
	    if (!failed () && a.kind != TypeFnVal::ARRAY)
	      fail (s->loc, "only arrays and ranges are iterated in a function "
			    "that returns a type");
	    items = a.a;
	    hi = items.size ();
	  }
	for (HOST_WIDE_INT k = lo; k < hi && !failed (); k++)
	  {
	    if (!tick (s->loc))
	      break;
	    env.scopes.emplace_back ();
	    if (!s->key_var.empty () && s->key_var != "_")
	      env.scopes.back ()[s->key_var] = TypeFnVal::of_int (k - lo);
	    if (!s->val_var.empty () && s->val_var != "_")
	      env.scopes.back ()[s->val_var] = range ? TypeFnVal::of_int (k)
					       : items[k];
	    Flow f = block (env, s->body, ret);
	    env.scopes.pop_back ();
	    if (f == RETURN)
	      return f;
	    if (f == BREAK)
	      break;
	  }
	return NEXT;
      }
    default:
      break;
    }
  fail (s->loc, "this statement is not available in a function that returns a "
		"type");
  return NEXT;
}

} // anonymous namespace

/* The type that T, a `$comptime(expr)` in the place of a type, stands for.
   Each is evaluated once for the type parameters that it is in.  */

VType *
comptime_fn_type (TypeRef *t, const TypeCtx &ctx)
{
  static std::map<std::pair<TypeRef *, std::string>, VType *> known;
  std::string key;
  if (ctx.subst)
    for (auto &s : *ctx.subst)
      key += s.first + "=" + (s.second ? s.second->cname : std::string ())
	     + ";";
  auto k = std::make_pair (t, key);
  auto it = known.find (k);
  if (it != known.end ())
    {
      if (!it->second)
	{
	  error_at (t->loc, "compile-time evaluation failed: the type depends "
			    "on itself");
	  it->second = bt.err;
	}
      return it->second;
    }
  known[k] = nullptr;
  Env env;
  env.mod = ctx.mod;
  env.file = ctx.file;
  if (ctx.subst)
    env.subst = *ctx.subst;
  Interp in;
  TypeFnVal v = in.expr (env, t->size);
  VType *r = in.type_of (v, t->loc);
  if (!r)
    {
      error_at (t->loc, "compile-time evaluation failed: %s",
		in.why.c_str ());
      if (in.where != UNKNOWN_LOCATION && in.where != t->loc)
	inform (in.where, "it failed here");
      r = bt.err;
    }
  known[k] = r;
  return r;
}

} // namespace vfe
