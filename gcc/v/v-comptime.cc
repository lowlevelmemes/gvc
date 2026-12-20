/* v-comptime.cc -- Compile time features of V: $if, $for, reflection,
   pseudo variables, $embed_file, $env, $d, $res, $zero.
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
#include "v-lower.h"
#include <time.h>

namespace vfe {

std::string target_os_name ();

/* ---------------------------------------------------------------------
   Pseudo variables.  */

static std::string
abs_path (const std::string &p)
{
  if (!p.empty () && p[0] == '/')
    return p;
  char buf[4096];
  if (getcwd (buf, sizeof buf))
    return std::string (buf) + "/" + p;
  return p;
}

time_t
build_time ()
{
  const char *sde = getenv ("SOURCE_DATE_EPOCH");
  if (sde && *sde)
    return (time_t) strtoll (sde, nullptr, 10);
  return time (nullptr);
}

static bool read_whole_file (const std::string &path, std::string &out);

/* The directory of the source file that E is in.  */

static std::string
source_dir (FnCtx &fc, Expr *e)
{
  std::string a = abs_path (fc.file ? fc.file->path : loc_file (e->loc));
  size_t sl = a.rfind ('/');
  return sl == std::string::npos ? "." : sl ? a.substr (0, sl) : "/";
}

/* What @VMODROOT is there: the directory of the nearest v.mod, or without
   one, as with the official compiler, that of the source file.  */

static std::string
vmod_root (FnCtx &fc, Expr *e)
{
  std::string dir = source_dir (fc, e), root = project_root_of (dir);
  return root.empty () ? dir : root;
}

/* The first seven digits of the hash of the commit that the git repository
   ROOT has checked out, or "".  */

static std::string
git_hash (const std::string &root)
{
  auto line = [] (const std::string &path) {
    std::string s;
    if (!read_whole_file (path, s))
      s.clear ();
    return s.substr (0, s.find_first_of ("\r\n"));
  };
  std::string git = root + "/.git", dir = line (git);
  /* A worktree names its directory, whose references are elsewhere.  */
  if (dir.compare (0, 8, "gitdir: ") == 0)
    git = dir[8] == '/' ? dir.substr (8) : root + "/" + dir.substr (8);
  std::string common = line (git + "/commondir");
  common = common.empty () ? git
	   : common[0] == '/' ? common : git + "/" + common;
  std::string h = line (git + "/HEAD");
  for (int i = 0; i < 8 && h.compare (0, 5, "ref: ") == 0; i++)
    {
      std::string ref = h.substr (5);
      h = line (git + "/" + ref);
      if (h.empty ())
	h = line (common + "/" + ref);
      std::string packed;
      if (h.empty () && read_whole_file (common + "/packed-refs", packed))
	{
	  size_t at = packed.find (" " + ref + "\n");
	  size_t nl = at == std::string::npos ? at : packed.rfind ('\n', at);
	  if (at != std::string::npos)
	    {
	      nl = nl == std::string::npos ? 0 : nl + 1;
	      h = packed.substr (nl, at - nl);
	    }
	}
    }
  return h.size () < 7 || h.compare (0, 5, "ref: ") == 0
	 ? std::string () : h.substr (0, 7);
}

/* Replace @DIR and @VMODROOT in PATH, that of a file that E names.  */

static void
expand_at_path (FnCtx &fc, Expr *e, std::string &path)
{
  const std::pair<const char *, std::string> names[]
    = { { "@VMODROOT", vmod_root (fc, e) }, { "@DIR", source_dir (fc, e) } };
  for (auto &n : names)
    for (size_t p = path.find (n.first); p != std::string::npos;
	 p = path.find (n.first, p + n.second.size ()))
      path.replace (p, strlen (n.first), n.second);
}

/* The type that the function F is of, as its declaration writes it: `Box[T]`
   of `fn (b &Box[T]) get ()`, or `Box` of `fn Box.new ()`.  */

static std::string
function_owner (FnInfo *f)
{
  if (f && f->generic_of)
    f = f->generic_of;
  if (!f || !f->decl)
    return "";
  if (!f->decl->is_method)
    return f->decl->static_type;
  const TypeRef *t = f->decl->receiver.type;
  while (t && t->kind != TR_NAME && t->elem)
    t = t->elem;
  if (!t || t->kind != TR_NAME)
    return f->recv ? f->recv->name : "";
  std::string s = t->name;
  for (size_t i = 0; i < t->args.size (); i++)
    s += (i ? ", " : "[") + t->args[i]->name;
  return t->args.empty () ? s : s + "]";
}

Value
lower_at_ident (FnCtx &fc, Expr *e)
{
  const std::string &n = e->name;
  std::string s;
  /* As with the official compiler, a function literal is of the function
     that it is in.  */
  FnInfo *fn = fc.fn ? fc.fn : fc.enclosing_fn;
  std::string owner = function_owner (fn);
  std::string fn_name = !fn ? "" : fn->decl ? fn->decl->name : fn->name;
  expanded_location x = expand_location (e->loc);
  std::string file = x.file ? x.file : "";
  if (n == "FN")
    s = fn_name;
  else if (n == "METHOD")
    s = owner.empty () ? fn_name : owner + "." + fn_name;
  else if (n == "MOD")
    s = fc.mod ? fc.mod->path : "main";
  else if (n == "STRUCT")
    s = owner;
  /* The file that a `#line` directive names, as it names it, as with the
     official compiler; @DIR stays that of the file of the source, as V's
     documentation has it.  */
  else if (n == "FILE")
    s = fc.file && file != fc.file->path ? file : abs_path (file);
  else if (n == "DIR")
    {
      std::string a = abs_path (fc.file ? fc.file->path : file);
      size_t sl = a.rfind ('/');
      s = sl == std::string::npos ? "." : a.substr (0, sl);
    }
  else if (n == "LINE")
    s = std::to_string (x.line);
  else if (n == "COLUMN")
    s = std::to_string (x.column);
  else if (n == "FILE_LINE")
    {
      size_t sl = file.rfind ('/');
      s = (sl == std::string::npos ? file : file.substr (sl + 1)) + ":"
	  + std::to_string (x.line);
    }
  else if (n == "LOCATION")
    {
      /* As the official compiler writes the functions of types.  */
      s = file + ":" + std::to_string (x.line) + ", ";
      if (!fn)
	s += fn_display_name (fc);
      else
	{
	  s += (fc.mod ? fc.mod->path : "main") + ".";
	  if (!owner.empty ())
	    s += owner + (fn->is_static_method ? "." : "{}.");
	  s += fn_name + (fn->is_static_method ? " (static)" : "");
	}
    }
  else if (n == "VEXE")
    s = "gvc";
  else if (n == "VEXEROOT" || n == "VROOT")
    s = "";
  else if (n == "VHASH" || n == "VCURRENTHASH")
    s = "gcc";
  else if (n == "VMODROOT")
    s = vmod_root (fc, e);
  else if (n == "VMOD_FILE" || n == "VMODHASH")
    {
      std::string root = vmod_root (fc, e);
      if (!read_whole_file (root + "/v.mod", s))
	{
	  error_at (e->loc, "%<@%s%> can only be used in projects that have a "
		    "%<v.mod%> file", n.c_str ());
	  return error_value ();
	}
      if (n == "VMODHASH" && (s = git_hash (root)).empty ())
	{
	  error_at (e->loc, "%<@VMODHASH%> needs the directory of the "
		    "%<v.mod%> file to be a git repository");
	  return error_value ();
	}
      for (size_t p; (p = s.find ("\r\n")) != std::string::npos;)
	s.erase (p, 1);
    }
  else if (n == "VMODULE")
    s = fc.mod ? fc.mod->path : "main";
  else if (n == "BUILD_DATE" || n == "BUILD_TIME" || n == "BUILD_TIMESTAMP")
    {
      time_t t = build_time ();
      struct tm tmv;
      gmtime_r (&t, &tmv);
      char buf[64];
      if (n == "BUILD_DATE")
	strftime (buf, sizeof buf, "%Y-%m-%d", &tmv);
      else if (n == "BUILD_TIME")
	strftime (buf, sizeof buf, "%H:%M:%S", &tmv);
      else
	snprintf (buf, sizeof buf, "%lld", (long long) t);
      s = buf;
    }
  else if (n == "OS")
    s = target_os_name ();
  else if (n == "CCOMPILER")
    s = "gcc";
  /* That of the official compiler whose files (`.c.v`) and conditions gvc
     takes.  */
  else if (n == "BACKEND")
    s = "c";
  else if (n == "PLATFORM")
    {
      s = comptime_ident_true ("amd64", false) ? "amd64"
	  : comptime_ident_true ("arm64", false) ? "arm64"
	  : comptime_ident_true ("i386", false) ? "i386"
	  : comptime_ident_true ("rv64", false) ? "rv64" : "unknown";
    }
  else
    {
      error_at (e->loc, "unknown pseudo variable %<@%s%>", n.c_str ());
      return error_value ();
    }
  return Value (build_v_string (s), bt.string);
}

/* ---------------------------------------------------------------------
   Compile-time conditions.  */

static VType *
comptime_type_of (FnCtx &fc, Expr *x)
{
  /* m.args[i].typ, the type of a parameter of the method m.  */
  if (x->kind == E_SELECTOR && (x->name == "typ" || x->name == "type")
      && x->a && x->a->kind == E_INDEX && x->a->b && x->a->b->kind == E_INT
      && x->a->a && x->a->a->kind == E_SELECTOR && x->a->a->name == "args"
      && x->a->a->a && x->a->a->a->kind == E_IDENT
      && fc.ct.count (x->a->a->a->name))
    {
      auto &b = fc.ct[x->a->a->a->name];
      if (!b.method)
	return nullptr;
      resolve_fn (b.method);
      unsigned long i = strtoul (x->a->b->name.c_str (), nullptr, 0);
      return i < b.method->params.size () ? b.method->params[i] : nullptr;
    }
  /* field.typ, m.return_type, v.typ, T, a variable.  */
  if (x->kind == E_SELECTOR && x->a && x->a->kind == E_IDENT
      && fc.ct.count (x->a->name))
    {
      auto &b = fc.ct[x->a->name];
      if (x->name == "typ" || x->name == "type")
	return b.type;
      if (x->name == "return_type")
	return b.method ? (resolve_fn (b.method), b.method->ret) : nullptr;
      if (x->name == "unaliased_typ")
	return b.type ? unalias (b.type) : nullptr;
    }
  /* `f is T` of the variable of `$for f in T.fields`, as with the
     official compiler: the type of the field, or variant, or parameter, or
     that of a function with the signature of the method.  */
  if (x->kind == E_IDENT && fc.ct.count (x->name))
    {
      auto &b = fc.ct[x->name];
      if (b.kind == "field" || b.kind == "variant" || b.kind == "param"
	  || b.kind == "method")
	return b.type;
    }
  VType *t = nullptr;
  if (is_type_expr (fc, x, &t))
    return t;
  /* T.unaliased_typ, what the type T, a parameter say, is an alias of;
     T.typ of a type parameter T, T itself (not of other types, as with
     the official compiler).  */
  if (x->kind == E_SELECTOR && x->name == "unaliased_typ" && x->a
      && is_type_expr (fc, x->a, &t) && t)
    return unalias (t);
  /* `typeof[T]().idx is $int', as of `.typ', as with the official
     compiler.  */
  if (x->kind == E_SELECTOR && x->a && x->a->kind == E_TYPEOF && x->a->type
      && (x->name == "idx" || x->name == "typ"
	  || x->name == "unaliased_typ"))
    {
      t = fc.resolve (x->a->type);
      return x->name == "unaliased_typ" ? unalias (t) : t;
    }
  if (x->kind == E_SELECTOR && (x->name == "typ" || x->name == "type")
      && x->a && x->a->kind == E_IDENT && !fc.lookup_var (x->a->name))
    {
      if (fc.subst.count (x->a->name))
	return fc.subst[x->a->name];
      if (is_type_expr (fc, x->a, &t))
	{
	  error_at (x->a->loc, "undefined ident: %qs", x->a->name.c_str ());
	  return nullptr;
	}
    }
  if (x->kind == E_IDENT)
    {
      LocalVar *lv = fc.lookup_var (x->name);
      /* What a smart cast narrows it to.  */
      if (lv)
	{
	  const SmartCast *c = fc.find_cast (x->name);
	  return c && c->to ? c->to : lv->type;
	}
    }
  return nullptr;
}

static bool
type_matches (VType *t, TypeRef *tr, FnCtx &fc)
{
  if (!t)
    return false;
  if (tr->kind == TR_NAME && !tr->name.empty () && tr->name[0] == '$')
    {
      const std::string &g = tr->name;
      VType *u = unalias (t);
      if (g == "$int")
	return u->kind == TK_INT || u->kind == TK_INT_LIT;
      if (g == "$float")
	return u->kind == TK_FLOAT || u->kind == TK_FLOAT_LIT;
      if (g == "$array")
	return u->kind == TK_ARRAY || u->kind == TK_FIXED;
      if (g == "$array_dynamic")
	return u->kind == TK_ARRAY;
      if (g == "$array_fixed")
	return u->kind == TK_FIXED;
      if (g == "$map")
	return u->kind == TK_MAP;
      if (g == "$struct")
	return u->kind == TK_STRUCT;
      if (g == "$enum")
	return u->kind == TK_ENUM;
      if (g == "$sumtype")
	return u->kind == TK_SUM;
      if (g == "$interface")
	return u->kind == TK_IFACE;
      if (g == "$alias")
	return t->kind == TK_ALIAS;
      if (g == "$function")
	return u->kind == TK_FN;
      if (g == "$option")
	return u->kind == TK_OPTION;
      if (g == "$string")
	return u->kind == TK_STRING;
      /* As with the official compiler, a voidptr is one, too.  */
      if (g == "$pointer")
	return u->kind == TK_PTR || u->kind == TK_VOIDPTR
	       || u->kind == TK_NIL;
      if (g == "$voidptr")
	return u->kind == TK_VOIDPTR;
      if (g == "$shared")
	return u->kind == TK_SHARED;
      return false;
    }
  VType *want = fc.resolve (tr);
  if (is_error (want))
    return false;
  if (want == t)
    return true;
  if (t->atomic_arg)
    return false;
  /* Function types, which V types by their signatures: an alias of one is
     any function of the signature, as with the official compiler.  */
  if (unalias (want)->kind == TK_FN && unalias (want) == unalias (t))
    return true;
  /* Interfaces: implementation check.  */
  if (unalias (want)->kind == TK_IFACE)
    return type_implements (unalias (t)->kind == TK_IFACE ? unalias (t) : t,
			    unalias (want));
  if (unalias (want)->kind == TK_SUM)
    return sum_variant_index (unalias (want), t) >= 0;
  return false;
}

/* The text of V, a string literal value, if it is one.  */

static bool
string_cst_text (const Value &v, std::string &out)
{
  if (!v.ok () || unalias (v.type)->kind != TK_STRING
      || TREE_CODE (v.t) != CONSTRUCTOR
      || CONSTRUCTOR_NELTS (v.t) < 2)
    return false;
  tree p = CONSTRUCTOR_ELT (v.t, 0)->value;
  STRIP_NOPS (p);
  if (TREE_CODE (p) != ADDR_EXPR)
    return false;
  tree sc = TREE_OPERAND (p, 0);
  if (TREE_CODE (sc) == ARRAY_REF)
    sc = TREE_OPERAND (sc, 0);
  tree len = CONSTRUCTOR_ELT (v.t, 1)->value;
  if (TREE_CODE (sc) != STRING_CST || TREE_CODE (len) != INTEGER_CST)
    return false;
  HOST_WIDE_INT n = tree_to_shwi (len);
  if (n < 0 || n > TREE_STRING_LENGTH (sc))
    return false;
  out.assign (TREE_STRING_POINTER (sc), n);
  return true;
}

static std::string attr_text (const Attr &a);
static std::vector<std::string> attr_strings (FnCtx &fc, const Attrs &as);

static std::string
trim_set (const std::string &s, const std::string &set, bool left, bool right)
{
  size_t b = 0, e = s.size ();
  if (left)
    while (b < e && set.find (s[b]) != std::string::npos)
      b++;
  if (right)
    while (e > b && set.find (s[e - 1]) != std::string::npos)
      e--;
  return s.substr (b, e - b);
}

/* Whether E, the initializer of an immutable local or a part of it, has
   a value known at compile time, as the official V compiler takes it:
   literals, enum values, constants and other such locals, and what `+`,
   `==`, `!=`, `&&`, `||`, `!`, `in`, `.len` and the string methods make
   of them.  M is the module of the names in E; LOCALS says whether they
   may be locals (not in the initializer of a constant).  */

static bool
comptime_static (FnCtx &fc, Expr *e, Module *m, bool locals, int depth)
{
  if (!e || depth > 64)
    return false;
  switch (e->kind)
    {
    case E_INT:
    case E_FLOAT:
    case E_STRING:
    case E_CHAR:
    case E_BOOL:
    case E_ENUM_VAL:
    case E_NIL:
    case E_NONE:
      return true;
    case E_PAREN:
      return comptime_static (fc, e->a, m, locals, depth + 1);
    case E_INDEX:
      /* A static slice of a string, text[start..end] or text[start..],
	 as with the official compiler, which takes no text[..end].  */
      return !e->flag && e->b && e->b->kind == E_RANGE && e->b->a
	     && comptime_static (fc, e->a, m, locals, depth + 1)
	     && comptime_static (fc, e->b->a, m, locals, depth + 1)
	     && (!e->b->b || comptime_static (fc, e->b->b, m, locals,
					      depth + 1));
    case E_IDENT:
      if (locals)
	{
	  if (fc.ct.count (e->name))
	    return true;
	  if (LocalVar *lv = fc.lookup_var (e->name))
	    return !lv->is_mut && lv->init_expr && lv->init_expr != e
		   && comptime_static (fc, lv->init_expr, m, true, depth + 1);
	}
      if (ConstInfo *c = find_const (m, e->name))
	return c->decl && c->decl->value && c->decl->value != e
	       && comptime_static (fc, c->decl->value, c->mod ? c->mod : m,
				   false, depth + 1);
      return false;
    case E_SELECTOR:
      {
	if (e->name == "len")
	  return comptime_static (fc, e->a, m, locals, depth + 1);
	if (!e->a || e->a->kind != E_IDENT)
	  return false;
	if (locals && fc.ct.count (e->a->name))
	  return e->name == "name" || e->name == "arg";
	VType *t = nullptr;
	if (is_type_expr (fc, e->a, &t))
	  return t && unalias (t)->kind == TK_ENUM;
	if (locals && fc.lookup_var (e->a->name))
	  return false;
	/* A constant of an imported module.  */
	if (fc.file)
	  {
	    FileScope &fs = file_scope (fc.file);
	    auto it = fs.aliases.find (e->a->name);
	    if (it != fs.aliases.end ())
	      if (ConstInfo *c = find_const (it->second, e->name))
		return c->decl && c->decl->value
		       && comptime_static (fc, c->decl->value,
					   c->mod ? c->mod : it->second, false,
					   depth + 1);
	  }
	return false;
      }
    case E_CALL:
      {
	static const char *const methods[] = {
	  "starts_with", "ends_with", "contains", "count", "all_before",
	  "all_after", "all_before_last", "all_after_last", "trim",
	  "trim_left", "trim_right", "trim_space", "trim_string_left",
	  "trim_string_right", "replace", "to_lower", "to_upper", "split",
	  "split_any", "fields"
	};
	if (!e->a || e->a->kind != E_SELECTOR)
	  return false;
	bool known = false;
	for (const char *x : methods)
	  known |= e->a->name == x;
	if (!known || !comptime_static (fc, e->a->a, m, locals, depth + 1))
	  return false;
	for (Expr *x : e->args)
	  if (!comptime_static (fc, x, m, locals, depth + 1))
	    return false;
	return true;
      }
    case E_INFIX:
      if (e->op == K_IN || e->op == T_NOT_IN)
	{
	  if (!comptime_static (fc, e->a, m, locals, depth + 1))
	    return false;
	  if (e->b && e->b->kind == E_ARRAY_LIT)
	    {
	      for (Expr *x : e->b->args)
		if (!comptime_static (fc, x, m, locals, depth + 1))
		  return false;
	      return true;
	    }
	  return comptime_static (fc, e->b, m, locals, depth + 1);
	}
      if (e->op == T_PLUS || e->op == T_EQ || e->op == T_NE
	  || e->op == T_AND || e->op == T_OR)
	return comptime_static (fc, e->a, m, locals, depth + 1)
	       && comptime_static (fc, e->b, m, locals, depth + 1);
      return false;
    case E_PREFIX:
      return e->op == T_NOT && comptime_static (fc, e->a, m, locals,
						depth + 1);
    default:
      return false;
    }
}

/* The initializer of the immutable local that E names, if its value is
   known at compile time (see comptime_static); not of a `$for'
   variable.  */

Expr *
comptime_local_init (FnCtx &fc, Expr *e)
{
  if (!e || e->kind != E_IDENT || fc.ct.count (e->name))
    return nullptr;
  LocalVar *lv = fc.lookup_var (e->name);
  if (!lv || lv->is_mut || !lv->init_expr || lv->init_expr == e
      || !comptime_static (fc, lv->init_expr, fc.mod, true, 0))
    return nullptr;
  return lv->init_expr;
}

/* Whether the local at the root of E, an operand of a comparison in
   a compile-time condition, if any, has a value known at compile time;
   reports why not, in the words of the official V compiler.  */

static bool
comptime_operand_ok (FnCtx &fc, Expr *e)
{
  Expr *r = e;
  for (;;)
    if (r->kind == E_PAREN && r->a)
      r = r->a;
    else if (r->kind == E_SELECTOR && r->a)
      r = r->a;
    else if (r->kind == E_CALL && r->a && r->a->kind == E_SELECTOR
	     && r->a->a)
      r = r->a->a;
    else
      break;
  if (r->kind != E_IDENT || fc.ct.count (r->name))
    return true;
  LocalVar *lv = fc.lookup_var (r->name);
  if (!lv)
    return true;
  if (lv->is_mut)
    {
      error_at (r->loc, "%qs is mut and may have changed since its "
		"definition", r->name.c_str ());
      return false;
    }
  if (!comptime_local_init (fc, r))
    {
      error_at (r->loc, "definition of %qs is unknown at compile time",
		r->name.c_str ());
      return false;
    }
  return true;
}

static bool comptime_int (FnCtx &fc, Expr *e, long long &out);

/* The compile-time value of the string expression E: literals,
   reflection names and constants, and pure string method chains of
   them, and static slices of them.  */

bool
comptime_string (FnCtx &fc, Expr *e, std::string &out)
{
  if (!e)
    return false;
  if (e->kind == E_PAREN)
    return comptime_string (fc, e->a, out);
  /* An attribute of a reflected method by its index, `method.attrs[0]`;
     past the last, an empty string, as with the official compiler, which
     takes those of fields and enum values at run time.  */
  if (e->kind == E_INDEX && !e->flag && e->b && e->b->kind != E_RANGE
      && e->a && e->a->kind == E_SELECTOR && e->a->name == "attrs"
      && e->a->a && e->a->a->kind == E_IDENT)
    {
      auto it = fc.ct.find (e->a->a->name);
      long long i;
      if (it == fc.ct.end () || !comptime_int (fc, e->b, i) || i < 0)
	return false;
      const FnCtx::ComptimeBinding &b = it->second;
      if (b.kind != "method" || !b.method || !b.method->decl)
	return false;
      std::vector<std::string> attrs
	= attr_strings (fc, b.method->decl->attrs);
      out = (size_t) i < attrs.size () ? attrs[i] : std::string ();
      return true;
    }
  if (e->kind == E_INDEX && !e->flag && e->b && e->b->kind == E_RANGE)
    {
      std::string s;
      long long lo = 0, hi;
      if (!comptime_string (fc, e->a, s)
	  || (e->b->a && !comptime_int (fc, e->b->a, lo)))
	return false;
      hi = (long long) s.size ();
      if (e->b->b && !comptime_int (fc, e->b->b, hi))
	return false;
      if (lo < 0 || hi < lo || hi > (long long) s.size ())
	return false;
      out = s.substr (lo, hi - lo);
      return true;
    }
  if (e->kind == E_IDENT)
    {
      /* Reflection strings, and immutable locals initialized from
	 compile-time strings.  */
      auto it = fc.ct.find (e->name);
      if (it != fc.ct.end () && it->second.kind == "string")
	{
	  out = it->second.str;
	  return true;
	}
      if (LocalVar *lv = fc.lookup_var (e->name))
	return !lv->is_mut && lv->init_expr && lv->init_expr != e
	       && comptime_string (fc, lv->init_expr, out);
      /* A constant of the module, of a compile-time string.  */
      if (ConstInfo *c = fc.mod ? find_const (fc.mod, e->name) : nullptr)
	if (c->decl && c->decl->value && c->decl->value != e
	    && !c->resolving)
	  {
	    c->resolving = true;
	    bool ok = comptime_string (fc, c->decl->value, out);
	    c->resolving = false;
	    return ok;
	  }
      /* The C dialect that the official compiler reports, of which gvc,
	 which generates no C, has its default.  */
      if (e->name == "c_std")
	{
	  out = "gnu11";
	  return true;
	}
    }
  /* os.path_separator, os.join_path(...): as the official V compiler
     evaluates them in compile-time paths.  */
  if (e->kind == E_SELECTOR && e->a && e->a->kind == E_IDENT
      && e->a->name == "os" && e->name == "path_separator"
      && !fc.lookup_var ("os"))
    {
      out = "/";
      return true;
    }
  if (e->kind == E_CALL && e->a && e->a->kind == E_SELECTOR && e->a->a
      && e->a->a->kind == E_IDENT && e->a->a->name == "os"
      && !fc.lookup_var ("os")
      && (e->a->name == "join_path" || e->a->name == "join_path_single"))
    {
      std::string r;
      for (auto *x : e->args)
	{
	  std::string t;
	  if (!comptime_string (fc, x, t))
	    return false;
	  if (t.empty ())
	    continue;
	  if (!r.empty () && r.back () != '/')
	    r += '/';
	  r += t;
	}
      out = r;
      return true;
    }
  if (e->kind == E_INFIX && e->op == T_PLUS)
    {
      std::string a, b;
      if (!comptime_string (fc, e->a, a) || !comptime_string (fc, e->b, b))
	return false;
      out = a + b;
      return true;
    }
  if (e->kind == E_CALL && e->a && e->a->kind == E_SELECTOR)
    {
      std::string r;
      if (!comptime_string (fc, e->a->a, r))
	return false;
      std::vector<std::string> a;
      for (auto *x : e->args)
	{
	  std::string t;
	  if (!comptime_string (fc, x, t))
	    return false;
	  a.push_back (t);
	}
      const std::string &m = e->a->name;
      auto lower = [] (std::string x)
	{
	  for (auto &c : x)
	    c = TOLOWER (c);
	  return x;
	};
      auto upper = [] (std::string x)
	{
	  for (auto &c : x)
	    c = TOUPPER (c);
	  return x;
	};
      if (m == "to_lower" && a.empty ())
	out = lower (r);
      else if (m == "to_upper" && a.empty ())
	out = upper (r);
      else if (m == "trim_space" && a.empty ())
	out = trim_set (r, " \t\n\v\f\r", true, true);
      else if (m == "trim" && a.size () == 1)
	out = trim_set (r, a[0], true, true);
      else if (m == "trim_left" && a.size () == 1)
	out = trim_set (r, a[0], true, false);
      else if (m == "trim_right" && a.size () == 1)
	out = trim_set (r, a[0], false, true);
      else if (m == "trim_string_left" && a.size () == 1)
	out = r.compare (0, a[0].size (), a[0]) == 0 ? r.substr (a[0].size ())
						       : r;
      else if (m == "trim_string_right" && a.size () == 1)
	out = (r.size () >= a[0].size ()
	       && r.compare (r.size () - a[0].size (), a[0].size (), a[0]) == 0)
	      ? r.substr (0, r.size () - a[0].size ()) : r;
      else if ((m == "all_before" || m == "all_before_last") && a.size () == 1)
	{
	  size_t pos = m == "all_before" ? r.find (a[0]) : r.rfind (a[0]);
	  out = pos == std::string::npos ? r : r.substr (0, pos);
	}
      else if ((m == "all_after" || m == "all_after_last") && a.size () == 1)
	{
	  size_t pos = m == "all_after" ? r.find (a[0]) : r.rfind (a[0]);
	  out = pos == std::string::npos ? r : r.substr (pos + a[0].size ());
	}
      else if (m == "replace" && a.size () == 2)
	{
	  out.clear ();
	  if (a[0].empty ())
	    out = r;
	  else
	    for (size_t i = 0; i < r.size ();)
	      if (r.compare (i, a[0].size (), a[0]) == 0)
		{
		  out += a[1];
		  i += a[0].size ();
		}
	      else
		out += r[i++];
	}
      else
	return false;
      return true;
    }
  bool saved = fc.discard;
  fc.discard = true;
  fc.push_stmts ();
  Value v = lower_expr (fc, e);
  fc.pop_stmts ();
  fc.discard = saved;
  return string_cst_text (v, out);
}

/* The compile-time value of the integer expression E.  */

static bool
comptime_int (FnCtx &fc, Expr *e, long long &out)
{
  if (!e)
    return false;
  if (fc.ct_fold)
    if (Expr *init = comptime_local_init (fc, e))
      return comptime_int (fc, init, out);
  if (e->kind == E_SELECTOR && e->name == "len")
    {
      std::string s;
      if (comptime_string (fc, e->a, s))
	{
	  out = (long long) s.size ();
	  return true;
	}
      /* The numbers of the attributes and of the parameters of the method
	 of a reflection loop.  */
      if (e->a && e->a->kind == E_SELECTOR && e->a->a
	  && e->a->a->kind == E_IDENT)
	{
	  auto it = fc.ct.find (e->a->a->name);
	  if (it != fc.ct.end () && it->second.kind == "method"
	      && it->second.method && it->second.method->decl)
	    {
	      FnInfo *m = it->second.method;
	      if (e->a->name == "attrs")
		{
		  out = (long long) attr_strings (fc, m->decl->attrs).size ();
		  return true;
		}
	      if (e->a->name == "args" || e->a->name == "params")
		{
		  resolve_fn (m);
		  out = (long long) m->params.size ();
		  return true;
		}
	    }
	}
    }
  if (e->kind == E_CALL && e->a && e->a->kind == E_SELECTOR
      && e->a->name == "count" && e->args.size () == 1)
    {
      std::string s, sub;
      if (comptime_string (fc, e->a->a, s)
	  && comptime_string (fc, e->args[0], sub) && !sub.empty ())
	{
	  long long n = 0;
	  for (size_t p = s.find (sub); p != std::string::npos;
	       p = s.find (sub, p + sub.size ()))
	    n++;
	  out = n;
	  return true;
	}
    }
  bool saved = fc.discard;
  fc.discard = true;
  fc.push_stmts ();
  Value v = lower_expr (fc, e);
  fc.pop_stmts ();
  fc.discard = saved;
  if (v.ok () && TREE_CODE (v.t) == INTEGER_CST)
    {
      out = tree_to_shwi (v.t);
      return true;
    }
  return false;
}

/* The compile-time value of E, a comparison: 1 or 0, or -1 if it has
   none.  */

static int
eval_comptime_compare (FnCtx &fc, Expr *e)
{
  /* Comparisons of compile-time strings and integers.  */
  std::string sa, sb;
  if (comptime_string (fc, e->a, sa) && comptime_string (fc, e->b, sb))
    {
      int c = sa.compare (sb);
      switch (e->op)
	{
	case T_EQ: return c == 0;
	case T_NE: return c != 0;
	case T_LT: return c < 0;
	case T_GT: return c > 0;
	case T_LE: return c <= 0;
	default: return c >= 0;
	}
    }
  long long ia, ib;
  if (comptime_int (fc, e->a, ia) && comptime_int (fc, e->b, ib))
    switch (e->op)
      {
      case T_EQ: return ia == ib;
      case T_NE: return ia != ib;
      case T_LT: return ia < ib;
      case T_GT: return ia > ib;
      case T_LE: return ia <= ib;
      default: return ia >= ib;
      }
  if (e->op != T_EQ && e->op != T_NE)
    return -1;
  /* Comparisons of reflection strings/ints, and of other constants.  */
  fc.push_stmts ();
  Value a = lower_expr (fc, e->a);
  Value b = lower_expr (fc, e->b, a.ok () ? a.type : nullptr);
  fc.pop_stmts ();
  if (!a.ok () || !b.ok ())
    return -1;
  tree ta = a.t, tb = b.t;
  if (TREE_CODE (ta) == INTEGER_CST && TREE_CODE (tb) == INTEGER_CST)
    return (tree_int_cst_equal (ta, tb) != 0) == (e->op == T_EQ);
  if (TREE_CODE (ta) == REAL_CST && TREE_CODE (tb) == REAL_CST)
    return (real_equal (TREE_REAL_CST_PTR (ta), TREE_REAL_CST_PTR (tb))
	    == (e->op == T_EQ));
  if (TREE_CODE (ta) == CONSTRUCTOR && TREE_CODE (tb) == CONSTRUCTOR
      && unalias (a.type)->kind == TK_STRING)
    {
      /* Compare the literal texts.  */
      tree pa = CONSTRUCTOR_ELT (ta, 0)->value;
      tree pb = CONSTRUCTOR_ELT (tb, 0)->value;
      STRIP_NOPS (pa);
      STRIP_NOPS (pb);
      if (TREE_CODE (pa) == ADDR_EXPR && TREE_CODE (pb) == ADDR_EXPR)
	{
	  tree sa = TREE_OPERAND (pa, 0), sb = TREE_OPERAND (pb, 0);
	  if (TREE_CODE (sa) == STRING_CST && TREE_CODE (sb) == STRING_CST)
	    {
	      bool eq = TREE_STRING_LENGTH (sa) == TREE_STRING_LENGTH (sb)
			&& memcmp (TREE_STRING_POINTER (sa),
				   TREE_STRING_POINTER (sb),
				   TREE_STRING_LENGTH (sa)) == 0;
	      return eq == (e->op == T_EQ);
	    }
	}
    }
  return -1;
}

/* What comptime_list_type gives for a name of no type.  */

static TypeRef
make_no_type_ref ()
{
  TypeRef r;
  r.kind = TR_NAME;
  return r;
}

static TypeRef no_type_ref = make_no_type_ref ();

/* The type that X, an element of the list of `T in [...]' in a
   compile-time condition, names, if it names one: a type, or a group of
   types such as `$int'.  */

static TypeRef *
comptime_list_type (FnCtx &fc, Expr *x)
{
  switch (x->kind)
    {
    case E_TYPE:
      return x->type;
    case E_COMPTIME_CALL:
      if (x->args.empty ())
	{
	  TypeRef *t = new TypeRef ();
	  t->kind = TR_NAME;
	  t->loc = x->loc;
	  t->name = "$" + x->name;
	  return t;
	}
      return nullptr;
    case E_IDENT:
    case E_SELECTOR:
      {
	/* A bare `map' names no type that a type is, as with the official
	   compiler (`$map' names the maps).  */
	if (x->kind == E_IDENT && x->name == "map" && x->targs.empty ()
	    && !fc.lookup_var (x->name))
	  return &no_type_ref;
	VType *vt = nullptr;
	if (!is_type_expr (fc, x, &vt))
	  return nullptr;
	if (x->kind == E_SELECTOR && (!x->a || x->a->kind != E_IDENT))
	  return nullptr;
	TypeRef *t = new TypeRef ();
	t->kind = TR_NAME;
	t->loc = x->loc;
	t->name = x->name;
	if (x->kind == E_SELECTOR)
	  t->mod = x->a->name;
	else
	  t->mod = x->mod;
	t->args = x->targs;
	return t;
      }
    case E_PREFIX:
      if (x->op == T_AMP && x->a)
	if (TypeRef *inner = comptime_list_type (fc, x->a))
	  {
	    TypeRef *t = new TypeRef ();
	    t->kind = TR_PTR;
	    t->loc = x->loc;
	    t->elem = inner;
	    return t;
	  }
      return nullptr;
    default:
      return nullptr;
    }
}

/* The compile-time value of E, `a in [...]' or `a !in [...]': whether
   the type of A is one of the listed types, or A one of the listed
   values; -1 if it has none.  */

static int
eval_comptime_in (FnCtx &fc, Expr *e)
{
  std::vector<TypeRef *> types;
  for (Expr *x : e->b->args)
    if (TypeRef *t = comptime_list_type (fc, x))
      types.push_back (t);
  bool found = false;
  if (!e->b->args.empty () && types.size () == e->b->args.size ())
    {
      VType *t = comptime_type_of (fc, e->a);
      if (!t)
	t = expr_type_quiet (fc, e->a);
      for (TypeRef *tr : types)
	found |= tr != &no_type_ref && type_matches (t, tr, fc);
    }
  else if (TypeRef *st = comptime_list_type (fc, e->a))
    {
      /* `$int in [a, b]', as `$match $int { a, b {' has it: whether the
	 type of a listed value is the type, or one of the group.  */
      for (Expr *x : e->b->args)
	{
	  VType *t = comptime_type_of (fc, x);
	  if (!t)
	    t = expr_type_quiet (fc, x);
	  found |= st != &no_type_ref && type_matches (t, st, fc);
	}
    }
  else
    {
      if (!comptime_operand_ok (fc, e->a))
	return -1;
      for (Expr *x : e->b->args)
	{
	  if (!comptime_operand_ok (fc, x))
	    return -1;
	  Expr eq = *e;
	  eq.op = T_EQ;
	  eq.b = x;
	  bool saved = fc.ct_fold;
	  fc.ct_fold = true;
	  int r = eval_comptime_compare (fc, &eq);
	  fc.ct_fold = saved;
	  if (r < 0)
	    {
	      error_at (x->loc, "condition cannot be evaluated at compile time");
	      return -1;
	    }
	  found |= r;
	}
    }
  return found == (e->op == K_IN);
}

/* A match whose subject is a reflected type, `match f.typ { int {' in a
   `$for', and whose patterns are all types: the compile-time if that
   picks its branch, as the official compiler takes such a match, or
   null.  */

Expr *
comptime_type_match (FnCtx &fc, Expr *e)
{
  Expr *s = e->a;
  if (!s || s->kind != E_SELECTOR || !s->a || s->a->kind != E_IDENT
      || !fc.ct.count (s->a->name)
      || (s->name != "typ" && s->name != "type"
	  && s->name != "unaliased_typ"))
    return nullptr;
  for (auto &br : e->matches)
    for (Expr *p : br.patterns)
      {
	TypeRef *t = comptime_list_type (fc, p);
	if (!t || t == &no_type_ref)
	  return nullptr;
      }
  Expr *r = new Expr ();
  r->kind = E_IF;
  r->loc = e->loc;
  r->is_comptime = true;
  for (auto &br : e->matches)
    {
      IfBranch ib;
      ib.loc = br.loc;
      ib.body = br.body;
      if (!br.is_else)
	{
	  Expr *list = new Expr ();
	  list->kind = E_ARRAY_LIT;
	  list->loc = br.loc;
	  list->args = br.patterns;
	  Expr *c = new Expr ();
	  c->kind = E_INFIX;
	  c->loc = br.loc;
	  c->op = K_IN;
	  c->a = s;
	  c->b = list;
	  ib.cond = c;
	}
      r->ifs.push_back (ib);
      if (br.is_else)
	break;
    }
  return r;
}

/* The schema that the attribute A, in the scope of FC, is a use of, or
   null.  */

static VType *
attr_schema_type (FnCtx &fc, const Attr *a)
{
  if (!a || a->name_is_string || a->name.empty ())
    return nullptr;
  std::string mod, n = a->name;
  size_t dot = n.rfind ('.');
  if (dot != std::string::npos)
    {
      mod = n.substr (0, dot);
      n = n.substr (dot + 1);
    }
  if (n.empty () || !ISUPPER (n[0]))
    return nullptr;
  /* In the module of the file that declares the attribute.  */
  TypeCtx ctx = fc.tctx ();
  if (a->file && a->file->mod)
    {
      ctx = TypeCtx ();
      ctx.mod = a->file->mod;
      ctx.file = a->file;
    }
  VType *t = lookup_type_name (mod, n, ctx, a->loc, true);
  if (!t || is_error (t))
    return nullptr;
  t = unalias (t);
  return t->kind == TK_STRUCT && t->decl
	 && find_attr (t->decl->attrs, "attribute") ? t : nullptr;
}

/* The schema that `attr is Schema`, E, tests the attribute ATTR of a
   reflection loop for, or null if E is no such test.  */

static VType *
attr_is_schema (FnCtx &fc, Expr *e)
{
  if (!e || e->kind != E_IS || !e->a || e->a->kind != E_IDENT || !e->type)
    return nullptr;
  auto it = fc.ct.find (e->a->name);
  if (it == fc.ct.end () || it->second.kind != "attr")
    return nullptr;
  if (e->type->kind != TR_NAME || !e->type->args.empty ())
    return nullptr;
  TypeCtx ctx = fc.tctx ();
  VType *t = lookup_type_name (e->type->mod, e->type->name, ctx,
			       e->type->loc, true);
  if (!t || is_error (t))
    return nullptr;
  t = unalias (t);
  return t->kind == TK_STRUCT && t->decl
	 && find_attr (t->decl->attrs, "attribute") ? t : nullptr;
}

/* The attributes AS as a loop over attributes has them, as with the
   official compiler: a call-style attribute that is no use of a schema is
   one of its first positional argument, if any, and one more of each of
   its other arguments, in order: `name_key` for a named one and `name_N`
   for the Nth positional one after the first.  */

Attrs
legacy_attrs (FnCtx &fc, const Attrs &as, bool schemas)
{
  Attrs out;
  for (auto &a : as)
    {
      if (!a.call_style)
	{
	  out.push_back (a);
	  continue;
	}
      /* A use of a schema is one attribute, of its first positional
	 argument, where `$if attr is Schema` can narrow it.  */
      bool schema = !schemas && attr_schema_type (fc, &a);
      Attr base = a;
      base.has_arg = false;
      base.arg_is_string = false;
      base.quote = 0;
      base.raw = false;
      base.arg.clear ();
      for (auto &x : a.args)
	if (x.key.empty ())
	  {
	    base.has_arg = true;
	    base.arg_is_string = x.kind == 's';
	    base.quote = x.quote;
	    base.raw = x.raw;
	    base.arg = x.kind == 'e' ? "." + x.text : x.text;
	    break;
	  }
      out.push_back (base);
      if (schema)
	continue;
      int positional = 0;
      for (auto &x : a.args)
	{
	  if (x.key.empty () && positional++ == 0)
	    continue;
	  Attr n;
	  n.name = a.name + "_"
		   + (x.key.empty () ? std::to_string (positional - 1) : x.key);
	  n.has_arg = true;
	  n.arg_is_string = x.kind == 's';
	  n.quote = x.quote;
	  n.raw = x.raw;
	  n.arg = x.kind == 'e' ? "." + x.text : x.text;
	  n.loc = x.loc;
	  out.push_back (n);
	}
    }
  return out;
}

/* The attributes AS as the strings of `attrs` show them, with all
   arguments of call-style attributes, uses of schemas too, as the
   official compiler has them.  */

static std::vector<std::string>
attr_strings (FnCtx &fc, const Attrs &as)
{
  std::vector<std::string> out;
  for (auto &a : legacy_attrs (fc, as, true))
    out.push_back (attr_text (a));
  return out;
}

/* Whether the compile-time condition E is `T is &V' of a V that names no
   type: as with the official compiler, it holds for references, and V is
   what T refers to in the branch.  Sets NAME to V's.  */

static bool
ref_pattern (FnCtx &fc, Expr *e, std::string &name)
{
  e = strip_parens (e);
  if (!e || e->kind != E_IS || fc.subst.empty () || !e->type
      || e->type->kind != TR_PTR || !e->type->elem)
    return false;
  TypeRef *v = e->type->elem;
  if (v->kind != TR_NAME || !v->mod.empty () || !v->args.empty ()
      || v->name.size () != 1 || !ISUPPER (v->name[0])
      || fc.subst.count (v->name) || (fc.mod && fc.mod->types.count (v->name)))
    return false;
  name = v->name;
  return true;
}

/* Whether the type that T names is, or is made of, one of a single capital
   letter that nothing declares, as V in `[]V'.  */

static bool
names_undeclared (FnCtx &fc, TypeRef *t)
{
  if (!t)
    return false;
  if (t->kind == TR_NAME && t->mod.empty () && t->args.empty ())
    return t->name.size () == 1 && ISUPPER (t->name[0])
	   && !fc.subst.count (t->name)
	   && !(fc.mod && fc.mod->types.count (t->name));
  return names_undeclared (fc, t->elem) || names_undeclared (fc, t->elem2);
}

/* Bind in FC what the condition E of a branch that is taken binds (see
   ref_pattern).  Returns the name that it bound, or an empty string.  */

std::string
bind_ref_pattern (FnCtx &fc, Expr *e)
{
  std::string name;
  if (!e || !ref_pattern (fc, e, name) || strip_parens (e)->flag)
    return "";
  VType *t = comptime_type_of (fc, strip_parens (e)->a);
  if (!t || t->kind != TK_PTR)
    return "";
  fc.subst[name] = t->elem;
  return name;
}

void
narrow_attr_schemas (FnCtx &fc, Expr *e,
		     std::vector<std::pair<std::string, VType *> > &saved,
		     bool truth)
{
  if (!e)
    return;
  if (e->kind == E_PAREN)
    return narrow_attr_schemas (fc, e->a, saved, truth);
  if (e->kind == E_PREFIX && e->op == T_NOT)
    return narrow_attr_schemas (fc, e->a, saved, !truth);
  /* Both sides of `a && b` hold where it does, and neither side of
     `a || b` where it does not.  */
  if (e->kind == E_INFIX
      && ((e->op == T_AND && truth) || (e->op == T_OR && !truth)))
    {
      narrow_attr_schemas (fc, e->a, saved, truth);
      narrow_attr_schemas (fc, e->b, saved, truth);
      return;
    }
  /* Where `a || b` holds, the side that held at compile time does, b
     where a does not, as with the official compiler, which narrows
     nothing where `a && b` does not hold.  */
  if (e->kind == E_INFIX && e->op == T_OR && truth)
    {
      if (eval_comptime_cond (fc, e->a))
	narrow_attr_schemas (fc, e->a, saved, true);
      else
	{
	  narrow_attr_schemas (fc, e->a, saved, false);
	  narrow_attr_schemas (fc, e->b, saved, true);
	}
      return;
    }
  if (VType *sch = attr_is_schema (fc, e))
    if (e->flag != truth)
      {
	auto &b = fc.ct[e->a->name];
	saved.push_back (std::make_pair (e->a->name, b.schema));
	b.schema = sch;
      }
}

bool
eval_comptime_cond (FnCtx &fc, Expr *e)
{
  if (!e)
    return false;
  switch (e->kind)
    {
    case E_PAREN:
      return eval_comptime_cond (fc, e->a);
    case E_PREFIX:
      {
	std::string v;
	if (e->op == T_NOT && flag_v_issue_compatible
	    && ref_pattern (fc, e->a, v))
	  return true;
      }
      if (e->op == T_NOT)
	return !eval_comptime_cond (fc, e->a);
      break;
    case E_INFIX:
      /* The right side of `a && b` is tested where a holds, and that of
	 `a || b` where it does not, attributes narrowed to schemas by
	 a.  */
      if (e->op == T_AND || e->op == T_OR)
	{
	  bool a = eval_comptime_cond (fc, e->a);
	  if (a == (e->op == T_OR))
	    return a;
	  std::vector<std::pair<std::string, VType *> > saved;
	  narrow_attr_schemas (fc, e->a, saved, a);
	  bool b = eval_comptime_cond (fc, e->b);
	  for (size_t k = saved.size (); k-- > 0;)
	    if (fc.ct.count (saved[k].first))
	      fc.ct[saved[k].first].schema = saved[k].second;
	  return b;
	}
      if ((e->op == K_IN || e->op == T_NOT_IN) && e->b
	  && e->b->kind == E_ARRAY_LIT)
	return eval_comptime_in (fc, e) > 0;
      /* `'x' in s' of strings known at compile time: whether s holds
	 x, as with the official compiler.  */
      if (e->op == K_IN || e->op == T_NOT_IN)
	{
	  std::string needle, hay;
	  if (comptime_string (fc, e->a, needle)
	      && comptime_string (fc, e->b, hay))
	    return (hay.find (needle) != std::string::npos)
		   == (e->op == K_IN);
	  /* `'x' in method.attrs`, `'x' !in method.attrs`.  */
	  if (e->b && e->b->kind == E_SELECTOR && e->b->name == "attrs"
	      && e->b->a && e->b->a->kind == E_IDENT)
	    {
	      auto it = fc.ct.find (e->b->a->name);
	      if (it != fc.ct.end () && it->second.kind == "method"
		  && it->second.method && it->second.method->decl
		  && comptime_string (fc, e->a, needle))
		{
		  bool found = false;
		  for (auto &at : attr_strings (fc,
						it->second.method->decl->attrs))
		    found |= at == needle;
		  return found == (e->op == K_IN);
		}
	    }
	}
      if (e->op == T_EQ || e->op == T_NE || e->op == T_LT || e->op == T_GT
	  || e->op == T_LE || e->op == T_GE)
	{
	  if (!comptime_operand_ok (fc, e->a)
	      || !comptime_operand_ok (fc, e->b))
	    return false;
	  bool saved = fc.ct_fold;
	  fc.ct_fold = true;
	  int r = eval_comptime_compare (fc, e);
	  fc.ct_fold = saved;
	  if (r >= 0)
	    return r;
	  if (e->op == T_EQ || e->op == T_NE)
	    {
	      error_at (e->loc, "condition cannot be evaluated at compile time");
	      return false;
	    }
	}
      break;
    case E_IDENT:
      /* An immutable local of a bool known at compile time, if not named
	 as a builtin flag, as with the official compiler.  */
      if (!fc.ct.count (e->name) && fc.lookup_var (e->name))
	{
	  bool flag = true;
	  comptime_ident_true (e->name, false, &flag);
	  if (!flag)
	    {
	      if (Expr *init = comptime_local_init (fc, e))
		return eval_comptime_cond (fc, init);
	      error_at (e->loc, "cannot evaluate %<$if%> condition %qs at "
			"compile time; use a runtime %<if%> instead",
			e->name.c_str ());
	      return false;
	    }
	}
      /* As with the official compiler, a constant of a bool known at
	 compile time is that bool, as one made with $d.  */
      if (!fc.ct.count (e->name) && !fc.lookup_var (e->name)
	  && find_const (fc.mod, e->name))
	{
	  fc.push_stmts ();
	  Value v = lower_expr (fc, e, bt.bool_);
	  fc.pop_stmts ();
	  if (v.ok () && unalias (v.type)->kind == TK_BOOL
	      && TREE_CODE (v.t) == INTEGER_CST)
	    return !integer_zerop (v.t);
	  /* Or of a condition known at compile time, as of the string
	     methods of a constant string.  */
	  ConstInfo *c = find_const (fc.mod, e->name);
	  Module *cm = c && c->mod ? c->mod : fc.mod;
	  if (c && c->decl && c->decl->value && c->decl->value != e
	      && !c->resolving
	      && comptime_static (fc, c->decl->value, cm, false, 0))
	    {
	      Module *saved_mod = fc.mod;
	      fc.mod = cm;
	      c->resolving = true;
	      bool r = eval_comptime_cond (fc, c->decl->value);
	      c->resolving = false;
	      fc.mod = saved_mod;
	      return r;
	    }
	}
      break;
    case E_IS:
      {
	/* `attr is Schema` of an attribute: whether it is a use of the
	   schema.  */
	if (VType *sch = attr_is_schema (fc, e))
	  {
	    bool r = attr_schema_type (fc, fc.ct[e->a->name].attr) == sch;
	    return e->flag ? !r : r;
	  }
	VType *t = comptime_type_of (fc, e->a);
	std::string v;
	/* The official compiler matches such patterns only in `T is &V',
	   not in what negates it, nor of types other than references.  */
	if (flag_v_issue_compatible && !fc.subst.empty ()
	    && (ref_pattern (fc, e, v) ? e->flag
		: names_undeclared (fc, e->type)))
	  return e->flag;
	bool r = ref_pattern (fc, e, v) ? t && t->kind == TK_PTR
		 : type_matches (t, e->type, fc);
	return e->flag ? !r : r;
      }
    case E_SELECTOR:
      /* field.is_embed, field.is_mut and the like.  */
      if (e->a && e->a->kind == E_IDENT && fc.ct.count (e->a->name))
	{
	  fc.push_stmts ();
	  Value v = lower_expr (fc, e, bt.bool_);
	  fc.pop_stmts ();
	  if (v.ok () && TREE_CODE (v.t) == INTEGER_CST)
	    return !integer_zerop (v.t);
	}
      break;
    case E_CALL:
      /* field.name.starts_with('x') and similar.  */
      if (e->a && e->a->kind == E_SELECTOR && e->args.size () == 1
	  && (e->a->name == "starts_with" || e->a->name == "ends_with"
	      || e->a->name == "contains"))
	{
	  std::string r, a;
	  if (comptime_string (fc, e->a->a, r)
	      && comptime_string (fc, e->args[0], a))
	    {
	      if (e->a->name == "starts_with")
		return r.compare (0, a.size (), a) == 0;
	      if (e->a->name == "ends_with")
		return r.size () >= a.size ()
		       && r.compare (r.size () - a.size (), a.size (), a) == 0;
	      return r.find (a) != std::string::npos;
	    }
	}
      /* method.attrs.contains('x'), as `'x' in method.attrs`.  */
      if (e->a && e->a->kind == E_SELECTOR && e->a->name == "contains"
	  && e->args.size () == 1 && e->a->a
	  && e->a->a->kind == E_SELECTOR && e->a->a->name == "attrs"
	  && e->a->a->a && e->a->a->a->kind == E_IDENT)
	{
	  auto it = fc.ct.find (e->a->a->a->name);
	  std::string a;
	  if (it != fc.ct.end () && it->second.kind == "method"
	      && it->second.method && it->second.method->decl
	      && comptime_string (fc, e->args[0], a))
	    {
	      for (auto &at : attr_strings (fc,
					    it->second.method->decl->attrs))
		if (at == a)
		  return 1;
	      return 0;
	    }
	}
      {
	fc.push_stmts ();
	Value v = lower_expr (fc, e, bt.bool_);
	fc.pop_stmts ();
	if (v.ok () && TREE_CODE (v.t) == INTEGER_CST)
	  return !integer_zerop (v.t);
	break;
      }
    default:
      break;
    }
  return eval_static_condition (e);
}

void
lower_comptime_if (FnCtx &fc, Stmt *s)
{
  /* `$if attr is Schema` gives ATTR the fields of the schema in the
     branch, and `$if attr !is Schema` in the `$else`.  */
  std::vector<std::pair<std::string, VType *> > saved;
  bool c = eval_comptime_cond (fc, s->expr);
  if (c || s->else_stmt)
    narrow_attr_schemas (fc, s->expr, saved, c);
  if (c)
    {
      std::string bound = bind_ref_pattern (fc, s->expr);
      fc.add (lower_block (fc, s->body));
      if (!bound.empty ())
	fc.subst.erase (bound);
    }
  else if (s->else_stmt)
    {
      if (s->else_stmt->kind == S_COMPTIME_IF)
	lower_comptime_if (fc, s->else_stmt);
      else
	fc.add (lower_block (fc, s->else_stmt->body));
    }
  for (size_t k = saved.size (); k-- > 0;)
    if (fc.ct.count (saved[k].first))
      fc.ct[saved[k].first].schema = saved[k].second;
}

/* ---------------------------------------------------------------------
   $for  */

static VType *
comptime_subject_type (FnCtx &fc, Expr *e)
{
  VType *t = nullptr;
  /* A variable of an outer $for: its type, as `f.variants` for a field F
     of a sum type.  */
  if (e->kind == E_IDENT && fc.ct.count (e->name) && fc.ct[e->name].type)
    return fc.ct[e->name].type;
  if (is_type_expr (fc, e, &t))
    return t;
  if (e->kind == E_IDENT)
    {
      LocalVar *lv = fc.lookup_var (e->name);
      if (lv)
	return lv->type;
    }
  /* `field.typ` of an outer `$for`: the type of the field, as in
     `$for v in field.typ.variants`.  */
  if (e->kind == E_SELECTOR && e->a && e->a->kind == E_IDENT
      && fc.ct.count (e->a->name))
    if (VType *rt = comptime_type_of (fc, e))
      return rt;
  fc.push_stmts ();
  Value v = lower_expr (fc, e);
  fc.pop_stmts ();
  return v.ok () ? v.type : nullptr;
}

/* The names of the parameters of functions of type T, which the type does
   not have: as with the official compiler, those of the first function
   that the compiled module declares with the type, or else those of the
   first literal of one.  */

static std::vector<std::string>
fn_type_param_names (VType *t)
{
  if (comp.current)
    for (FnInfo *f : comp.current->all_fns)
      {
	if (!f->decl || f->decl->is_method || f->is_c || f->is_generic
	    || f->is_static_method || f->generic_of
	    || f->decl->sig.params.size () != t->params.size ())
	  continue;
	resolve_fn (f);
	std::vector<VType *> ps;
	std::vector<bool> muts;
	value_params (f, ps, muts);
	if (fn_type (ps, muts, f->ret, f->variadic, f->c_variadic) == t)
	  return f->param_names;
      }
  return t->param_names;
}

void
lower_comptime_for (FnCtx &fc, Stmt *s)
{
  Expr *src = s->expr;
  /* $for part in 'a/b'.split('/'): unrolled, each part a literal.  */
  if (src->kind == E_CALL && src->a && src->a->kind == E_SELECTOR
      && (src->a->name == "split" || src->a->name == "split_any"
	  || src->a->name == "fields"))
    {
      std::string str, sep;
      const std::string &m = src->a->name;
      if (!comptime_string (fc, src->a->a, str)
	  || (m != "fields" && (src->args.size () != 1
				|| !comptime_string (fc, src->args[0], sep))))
	{
	  error_at (src->loc, "%<$for%> needs a compile-time string");
	  return;
	}
      std::vector<std::string> parts;
      if (m == "fields")
	{
	  std::string cur;
	  for (char c : str)
	    if (ISSPACE (c))
	      {
		if (!cur.empty ())
		  parts.push_back (cur);
		cur.clear ();
	      }
	    else
	      cur += c;
	  if (!cur.empty ())
	    parts.push_back (cur);
	}
      else if (m == "split_any")
	{
	  std::string cur;
	  for (char c : str)
	    if (sep.find (c) != std::string::npos)
	      {
		parts.push_back (cur);
		cur.clear ();
	      }
	    else
	      cur += c;
	  parts.push_back (cur);
	}
      else if (sep.empty ())
	for (char c : str)
	  parts.push_back (std::string (1, c));
      else
	{
	  size_t b = 0;
	  for (size_t p = str.find (sep); p != std::string::npos;
	       p = str.find (sep, b))
	    {
	      parts.push_back (str.substr (b, p - b));
	      b = p + sep.size ();
	    }
	  parts.push_back (str.substr (b));
	}
      for (auto &part : parts)
	{
	  auto saved = fc.ct.count (s->val_var) ? fc.ct[s->val_var]
						 : FnCtx::ComptimeBinding ();
	  bool had = fc.ct.count (s->val_var);
	  FnCtx::ComptimeBinding b;
	  b.kind = "string";
	  b.str = part;
	  b.depth = fc.scopes.size ();
	  fc.ct[s->val_var] = b;
	  fc.add (lower_block (fc, s->body));
	  if (had)
	    fc.ct[s->val_var] = saved;
	  else
	    fc.ct.erase (s->val_var);
	}
      return;
    }
  if (src->kind != E_SELECTOR)
    {
      error_at (src->loc, "unsupported %<$for%> source");
      return;
    }
  std::string what = src->name;
  auto run = [&] (FnCtx::ComptimeBinding b) {
    auto saved = fc.ct.count (s->val_var) ? fc.ct[s->val_var]
					   : FnCtx::ComptimeBinding ();
    bool had = fc.ct.count (s->val_var);
    b.depth = fc.scopes.size ();
    fc.ct[s->val_var] = b;
    /* A variant names its type, as in `value is variant`.  */
    bool as_type = b.kind == "variant" && b.type
		   && !fc.local_types.count (s->val_var);
    if (as_type)
      fc.local_types[s->val_var] = b.type;
    fc.add (lower_block (fc, s->body));
    if (as_type)
      fc.local_types.erase (s->val_var);
    if (had)
      fc.ct[s->val_var] = saved;
    else
      fc.ct.erase (s->val_var);
  };
  if (what == "params" && src->a->kind == E_IDENT
      && (fc.ct.count (src->a->name)
	  || (!fc.lookup_var (src->a->name) && fc.mod
	      && fc.mod->fns.count (src->a->name))))
    {
      /* Those of the method of an outer `$for`, or those of a function of
	 the module that the name names, as with the official compiler.  */
      FnInfo *m = fc.ct.count (src->a->name) ? fc.ct[src->a->name].method
		  : fc.mod->fns[src->a->name];
      if (!m)
	return;
      resolve_fn (m);
      for (size_t i = 0; i < m->params.size (); i++)
	{
	  FnCtx::ComptimeBinding b;
	  b.kind = "param";
	  b.type = m->params[i];
	  b.str = m->param_names[i];
	  b.index = (int) i;
	  run (b);
	}
      return;
    }
  /* Those of a function type, though not of an alias of one, as with the
     official compiler.  */
  if (what == "params")
    if (VType *t = comptime_subject_type (fc, src->a))
      if (unalias (t)->kind == TK_FN)
	{
	  std::vector<std::string> names;
	  if (t->kind == TK_FN)
	    names = fn_type_param_names (t);
	  for (size_t i = 0; i < names.size () && i < t->params.size (); i++)
	    {
	      FnCtx::ComptimeBinding b;
	      b.kind = "param";
	      b.type = t->params[i];
	      b.str = names[i];
	      b.index = (int) i;
	      run (b);
	    }
	  return;
	}
  /* `$for attr in method.attributes` and `field.attributes`: the
     attributes of the method or of the field that an outer `$for`
     binds, as with the official compiler.  */
  if (what == "attributes" && src->a->kind == E_IDENT
      && fc.ct.count (src->a->name)
      && (fc.ct[src->a->name].method || fc.ct[src->a->name].field
	  || (fc.ct[src->a->name].kind == "value"
	      && fc.ct[src->a->name].owner)))
    {
      const FnCtx::ComptimeBinding &ob = fc.ct[src->a->name];
      const Attrs *as = nullptr;
      if (ob.method && ob.method->decl)
	as = &ob.method->decl->attrs;
      else if (ob.field && ob.field->attrs)
	as = ob.field->attrs;
      /* Those of an enum value of `$for value in E.values`, as V's
	 documentation has them.  */
      else if (ob.kind == "value" && unalias (ob.owner)->en
	       && (size_t) ob.index < unalias (ob.owner)->en->attrs.size ())
	as = unalias (ob.owner)->en->attrs[ob.index];
      if (!as)
	return;
      Attrs copy = legacy_attrs (fc, *as);
      for (auto &a : copy)
	{
	  FnCtx::ComptimeBinding b;
	  b.kind = "attr";
	  b.owner = ob.owner;
	  b.attr = &a;
	  b.str = a.name;
	  run (b);
	}
      return;
    }
  /* `$for attr in f.attributes` of a function, one of an imported module
   too, a static method, or an immutable variable given one, as with the
   official compiler.  */
  if (what == "attributes")
    {
      std::function<const Attrs *(Expr *, int)> fn_attrs
	= [&] (Expr *x, int depth) -> const Attrs * {
	    x = strip_parens (x);
	    if (!x || depth > 4)
	      return nullptr;
	    if (x->kind == E_IDENT)
	      {
		if (LocalVar *lv = fc.lookup_var (x->name))
		  return !lv->is_mut && lv->init_expr
			 ? fn_attrs (lv->init_expr, depth + 1) : nullptr;
		if (fc.mod && fc.mod->fns.count (x->name)
		    && fc.mod->fns[x->name]->decl)
		  return &fc.mod->fns[x->name]->decl->attrs;
		return nullptr;
	      }
	    /* `mod.fn` of an imported module.  */
	    if (x->kind == E_SELECTOR && x->a && x->a->kind == E_IDENT
		&& !fc.lookup_var (x->a->name) && fc.file)
	      {
		FileScope &fs = file_scope (fc.file);
		auto it = fs.aliases.find (x->a->name);
		if (it != fs.aliases.end ())
		  {
		    auto ft = it->second->fns.find (x->name);
		    return ft != it->second->fns.end () && ft->second->decl
			   ? &ft->second->decl->attrs : nullptr;
		  }
	      }
	    /* A static method only through a variable given it.  */
	    if (x->kind == E_SELECTOR && depth > 0 && x->a
		&& x->a->kind == E_IDENT && !fc.lookup_var (x->a->name))
	      if (VType *tt = lookup_type_name ("", x->a->name, fc.tctx (),
						x->loc, true))
		{
		  auto it = tt->methods.find ("static:" + x->name);
		  if (it != tt->methods.end () && it->second->decl)
		    return &it->second->decl->attrs;
		}
	    return nullptr;
	  };
      Expr *sx = strip_parens (src->a);
      if (sx->kind == E_SELECTOR && sx->a && sx->a->kind == E_IDENT
	  && !fc.lookup_var (sx->a->name)
	  && lookup_type_name ("", sx->a->name, fc.tctx (), sx->loc, true))
	{
	  error_at (sx->loc, "%<$for%> expects a type name or variable name "
		    "to be used here, but %qs is not a type or variable name",
		    expr_to_string (sx).c_str ());
	  return;
	}
      if (const Attrs *as = fn_attrs (src->a, 0))
	{
	  Attrs copy = legacy_attrs (fc, *as);
	  for (auto &a : copy)
	    {
	      FnCtx::ComptimeBinding b;
	      b.kind = "attr";
	      b.owner = nullptr;
	      b.attr = &a;
	      b.str = a.name;
	      run (b);
	    }
	  return;
	}
    }
  VType *t = comptime_subject_type (fc, src->a);
  if (!t || is_error (t))
    {
      error_at (src->loc, "cannot reflect on %qs",
		expr_to_string (src->a).c_str ());
      return;
    }
  VType *u = unalias (t);
  /* `$for f in c.fields` with `c &T`: the fields of T.  */
  while (u->kind == TK_PTR)
    u = unalias (u->elem);
  if (what == "fields")
    {
      if (u->kind == TK_IFACE)
	{
	  /* The fields of an interface.  */
	  resolve_iface (u);
	  for (auto &f : u->iface->fields)
	    {
	      FnCtx::ComptimeBinding b;
	      b.kind = "field";
	      b.owner = u;
	      b.field = &f;
	      b.type = f.type;
	      b.str = f.name;
	      run (b);
	    }
	  return;
	}
      if (u->kind != TK_STRUCT)
	{
	  /* As with the official compiler, a type argument that is not a
	     struct has no fields.  */
	  if (!fc.subst.empty ())
	    return;
	  error_at (src->loc, "%qs is not a struct", t->name.c_str ());
	  return;
	}
      resolve_struct (u);
      for (auto &f : u->st->fields)
	{
	  FnCtx::ComptimeBinding b;
	  b.kind = "field";
	  b.owner = u;
	  b.field = &f;
	  b.type = f.type;
	  b.str = f.name;
	  run (b);
	}
      return;
    }
  if (what == "methods")
    {
      std::vector<std::pair<std::string, FnInfo *> > ms;
      for (auto &kv : t->methods)
	if (kv.first.compare (0, 7, "static:") != 0 && kv.second->decl
	    && !kv.second->decl->is_operator)
	  ms.push_back (kv);
      /* The methods of an instance of a generic struct are those of its
	 template, for its type arguments.  */
      if (t->generic_of)
	for (auto &kv : t->generic_of->methods)
	  if (kv.first.compare (0, 7, "static:") != 0 && kv.second->decl
	      && !kv.second->decl->is_operator && !t->methods.count (kv.first))
	    if (FnInfo *mi = find_method (t, kv.first, nullptr))
	      if (mi->decl)
		ms.push_back ({ kv.first, mi });
      /* As with the official compiler, an alias has those of the type that
	 it names in the end too, but not those of the aliases between.  */
      if (t->kind == TK_ALIAS && u != t)
	{
	  std::set<std::string> base;
	  for (VType *b : { u, u->generic_of })
	    if (b)
	      for (auto &kv : b->methods)
		if (kv.first.compare (0, 7, "static:") != 0
		    && kv.second->decl && !kv.second->decl->is_operator
		    && !t->methods.count (kv.first)
		    && base.insert (kv.first).second)
		  if (FnInfo *mi = find_method (u, kv.first, nullptr))
		    if (mi->decl)
		      ms.push_back ({ kv.first, mi });
	}
      std::sort (ms.begin (), ms.end (),
		 [] (const std::pair<std::string, FnInfo *> &a,
		     const std::pair<std::string, FnInfo *> &b) {
		   return a.second->decl->loc < b.second->decl->loc;
		 });
      for (auto &kv : ms)
	{
	  FnCtx::ComptimeBinding b;
	  b.kind = "method";
	  b.owner = t;
	  b.method = kv.second;
	  b.str = kv.first;
	  resolve_fn (kv.second);
	  /* As with the official V compiler, the type of a method is that of
	     a function of its parameters, but for its receiver.  */
	  std::vector<VType *> ps;
	  std::vector<bool> muts;
	  value_params (kv.second, ps, muts);
	  b.type = fn_type (ps, muts, kv.second->ret, kv.second->variadic,
			    kv.second->c_variadic);
	  run (b);
	}
      return;
    }
  if (what == "values")
    {
      if (u->kind != TK_ENUM)
	{
	  error_at (src->loc, "%qs is not an enum", t->name.c_str ());
	  return;
	}
      resolve_enum (u);
      for (size_t i = 0; i < u->en->names.size (); i++)
	{
	  FnCtx::ComptimeBinding b;
	  b.kind = "value";
	  b.owner = t;
	  b.index = (int) i;
	  b.str = (u->en->escaped[i] ? "@" : "") + u->en->names[i];
	  b.type = t;
	  run (b);
	}
      return;
    }
  if (what == "variants")
    {
      if (u->kind != TK_SUM)
	{
	  error_at (src->loc, "%qs is not a sum type", t->name.c_str ());
	  return;
	}
      const std::vector<VType *> &vs = sum_variants (u);
      for (size_t i = 0; i < vs.size (); i++)
	{
	  FnCtx::ComptimeBinding b;
	  b.kind = "variant";
	  b.owner = t;
	  b.index = (int) i;
	  b.type = vs[i];
	  b.str = vs[i] ? vs[i]->name : "";
	  run (b);
	}
      return;
    }
  if (what == "attributes")
    {
      if (!u->decl)
	return;
      Attrs copy = legacy_attrs (fc, u->decl->attrs);
      for (auto &a : copy)
	{
	  FnCtx::ComptimeBinding b;
	  b.kind = "attr";
	  b.owner = t;
	  b.attr = &a;
	  b.str = a.name;
	  run (b);
	}
      return;
    }
  error_at (src->loc, "unsupported %<$for%> source %qs", what.c_str ());
}

/* An attribute as reflection shows it: `name`, `name: arg` or
   `name: 'arg'`, with strings in the quotes they are written in, and raw
   ones as `r'...'`, the name of `@[r'name']` too.  */

static std::string
attr_text (const Attr &a)
{
  std::string q (1, a.quote ? a.quote : '\'');
  std::string r = a.raw ? "r" : "";
  if (!a.has_arg)
    return a.name_is_string && a.raw ? r + q + a.name + q : a.name;
  if (a.arg_is_string)
    return a.name + ": " + r + q + a.arg + q;
  return a.name + ": " + a.arg;
}

/* The type index of T, as typeof(T).idx has it: a stable hash of its
   name.  As with the official compiler, bits 16 to 23 are left for the
   depth of a reference.  __v_iface_type_idx in libv computes the same.  */

tree
type_index_cst (VType *t)
{
  /* As with the official compiler, the builtin types have fixed indexes,
     and a reference adds 65536 times its depth to that of its type.  */
  static const std::map<std::string, int> fixed = {
    { "void", 1 }, { "voidptr", 2 }, { "byteptr", 3 }, { "charptr", 4 },
    { "i8", 5 }, { "i16", 6 }, { "i32", 7 }, { "int", 8 },
    { "i64", 9 }, { "isize", 10 }, { "u8", 11 }, { "u16", 12 }, { "u32", 13 },
    { "u64", 14 }, { "uint", 15 }, { "usize", 15 }, { "f32", 16 },
    { "f64", 17 }, { "char", 18 }, { "bool", 19 }, { "none", 20 },
    { "string", 21 }, { "rune", 22 }, { "thread", 29 }, { "nil", 31 } };
  /* An option or a result has the index of what it wraps, as with the
     official compiler.  */
  while (t && (t->kind == TK_OPTION || t->kind == TK_RESULT) && t->elem)
    t = t->elem;
  /* A literal is of the type that it defaults to.  */
  if (t && t->kind == TK_INT_LIT)
    t = bt.int_;
  else if (t && t->kind == TK_FLOAT_LIT)
    t = bt.f64;
  int depth = 0;
  while (t && t->kind == TK_PTR && t->elem && depth < 255)
    {
      t = t->elem;
      depth++;
    }
  if (t)
    {
      auto it = fixed.find (t->name);
      if (it != fixed.end ())
	return isize_cst (it->second + (depth << 16));
    }
  uint32_t h = 2166136261u;
  /* That of a function type, whose name does not tell all of its
     parameters apart, is one of its C name.  */
  std::string tn = !t ? "" : t->kind == TK_FN ? t->cname : t->name;
  for (char ch : tn)
    h = (h ^ (unsigned char) ch) * 16777619u;
  h = (h ^ h >> 15) & 0x7f00ffff;
  /* Not one of the fixed ones.  */
  return isize_cst ((h < 64 ? h + 64 : h) + (depth << 16));
}

/* The struct NAME of the builtin module, or null.  */

static VType *
builtin_struct (const char *name)
{
  if (!comp.builtin || !comp.builtin->types.count (name))
    return nullptr;
  VType *t = unalias (comp.builtin->types[name]);
  if (t->kind != TK_STRUCT)
    return nullptr;
  resolve_struct (t);
  return t;
}

/* The attributes ATTRS as a []VAttribute.  */

static Value
attribute_array (FnCtx &fc, const std::vector<Attr> *attrs, location_t loc)
{
  VType *vt = builtin_struct ("VAttribute");
  if (!vt)
    return error_value ();
  /* As with the official compiler, the run-time view has uses of schemas
     as the other call-style attributes too.  */
  std::vector<tree> elems;
  if (attrs)
    for (auto &a : legacy_attrs (fc, *attrs, true))
      elems.push_back (reflected_attribute (fc, &a, loc).t);
  return make_array_from (fc, array_of (vt), elems);
}

static Value comptime_property (FnCtx &fc, FnCtx::ComptimeBinding &b,
				const std::string &n, location_t loc,
				bool quiet);

/* The reflection variable B as a value of the builtin struct ST: each of
   its fields that B has a property for has that property, the others
   are zero.  */

static Value
reflected_struct (FnCtx &fc, FnCtx::ComptimeBinding &b, VType *st,
		  location_t loc)
{
  /* The type first: it lays out the fields.  */
  tree gt = gcc_type (st);
  vec<constructor_elt, va_gc> *ce = NULL;
  for (auto &f : st->st->fields)
    {
      Value v = comptime_property (fc, b, f.name, loc, true);
      if (!v.ok () || is_error (v.type))
	v = zero_val (f.type);
      if (!v.ok ())
	continue;
      CONSTRUCTOR_APPEND_ELT (ce, f.field,
			      fold_convert (gcc_type (f.type), v.t));
    }
  return Value (build_constructor (gt, ce), st);
}

/* A reflection variable used as a value: a FieldData, an EnumData, a
   FunctionData, a VariantData or a FunctionParam of the builtin module,
   as in the official V compiler.  */

Value
reflected_value (FnCtx &fc, const std::string &var, location_t loc)
{
  FnCtx::ComptimeBinding &b = fc.ct[var];
  const char *name = b.kind == "field" ? "FieldData"
		     : b.kind == "value" ? "EnumData"
		     : b.kind == "method" ? "FunctionData"
		     : b.kind == "variant" ? "VariantData"
		     : b.kind == "param" ? "FunctionParam" : nullptr;
  VType *st = name ? builtin_struct (name) : nullptr;
  if (!st)
    {
      error_at (loc, "%qs is a compile-time reflection variable",
		var.c_str ());
      return error_value ();
    }
  return reflected_struct (fc, b, st, loc);
}

/* The property N of the reflection variable B: field.name, m.name,
   e.value, ...  Unknown properties are an error, unless QUIET.  */

static Value
comptime_property (FnCtx &fc, FnCtx::ComptimeBinding &b, const std::string &n,
		   location_t loc, bool quiet)
{
  /* A field of the schema that `$if attr is Schema` narrows the attribute
     to, which takes precedence over the members of a VAttribute: what the
     use gives it, by its position or by its name.  */
  if (b.kind == "attr" && b.attr && b.schema)
    {
      resolve_struct (b.schema);
      auto &fields = b.schema->st->fields;
      size_t k = 0;
      while (k < fields.size () && fields[k].name != n)
	k++;
      if (k < fields.size ())
	{
	  std::vector<AttrArg> args = attr_args (*b.attr);
	  const AttrArg *x = nullptr;
	  for (auto &y : args)
	    if (y.key == n)
	      x = &y;
	  size_t pi = 0;
	  for (auto &y : args)
	    if (!x && y.key.empty () && pi++ == k)
	      x = &y;
	  VType *ft = fields[k].type;
	  VType *u = unalias (ft);
	  if (u->kind == TK_ENUM)
	    resolve_enum (u);
	  if (x && u->kind == TK_STRING)
	    return Value (build_v_string (x->text), ft);
	  if (x && u->kind == TK_BOOL)
	    return Value (fold_convert (gcc_type (ft),
					build_bool (x->text == "true")), ft);
	  if (x && u->kind == TK_INT)
	    {
	      /* As V reads number literals: `010` is ten.  */
	      std::string t;
	      for (char c : x->text)
		if (c != '_')
		  t += c;
	      bool neg = !t.empty () && t[0] == '-';
	      if (neg)
		t = t.substr (1);
	      int base = 10;
	      if (t.size () > 2 && t[0] == '0'
		  && (t[1] == 'x' || t[1] == 'X' || t[1] == 'o' || t[1] == 'b'))
		{
		  base = t[1] == 'b' ? 2 : t[1] == 'o' ? 8 : 16;
		  t = t.substr (2);
		}
	      unsigned long long v = strtoull (t.c_str (), nullptr, base);
	      return Value (build_int_cst (gcc_type (ft),
					   neg ? -(long long) v : (long long) v),
			    ft);
	    }
	  if (x && u->kind == TK_ENUM && u->en)
	    for (size_t i = 0; i < u->en->names.size (); i++)
	      if (u->en->names[i] == x->text)
		return Value (build_int_cst (gcc_type (u), u->en->values[i]),
			      ft);
	  error_at (loc, "field %qs of attribute %qs has no value of its type",
		    n.c_str (), b.attr->name.c_str ());
	  return error_value ();
	}
    }
  if (n == "name")
    return Value (build_v_string (b.str), bt.string);
  if (b.kind == "field")
    {
      if (n == "attrs")
	{
	  std::vector<tree> elems;
	  if (b.field && b.field->attrs)
	    for (auto &a : attr_strings (fc, *b.field->attrs))
	      elems.push_back (build_v_string (a));
	  return make_array_from (fc, array_of (bt.string), elems);
	}
      if (n == "is_pub")
	return Value (build_bool (b.field->is_pub), bt.bool_);
      if (n == "is_mut")
	return Value (build_bool (b.field->is_mut), bt.bool_);
      if (n == "is_embed")
	return Value (build_bool (b.field->is_embed), bt.bool_);
      /* As with the official compiler, the kind of a field is that of
	 what an option holds, a shared field shares, which counts as an
	 indirection, and references refer to.  */
      VType *ft = b.type;
      bool is_opt = unalias (ft)->kind == TK_OPTION && unalias (ft)->elem;
      if (is_opt)
	ft = unalias (ft)->elem;
      bool is_shared = unalias (ft)->kind == TK_SHARED && unalias (ft)->elem;
      int ind = 0;
      if (is_shared)
	{
	  ft = unalias (ft)->elem;
	  ind++;
	}
      while (unalias (ft)->kind == TK_PTR && unalias (ft)->elem)
	{
	  ft = unalias (ft)->elem;
	  ind++;
	}
      TypeKind fk = unalias (ft)->kind;
      if (n == "is_array")
	return Value (build_bool (fk == TK_ARRAY), bt.bool_);
      if (n == "is_map")
	return Value (build_bool (fk == TK_MAP), bt.bool_);
      if (n == "is_struct")
	return Value (build_bool (fk == TK_STRUCT), bt.bool_);
      if (n == "is_option")
	return Value (build_bool (is_opt), bt.bool_);
      if (n == "is_enum")
	return Value (build_bool (fk == TK_ENUM), bt.bool_);
      if (n == "is_chan")
	return Value (build_bool (fk == TK_CHAN), bt.bool_);
      if (n == "is_shared")
	return Value (build_bool (is_shared), bt.bool_);
      if (n == "is_atomic")
	return Value (build_bool (b.field && b.field->is_atomic), bt.bool_);
      if (n == "is_alias")
	return Value (build_bool (ft->kind == TK_ALIAS), bt.bool_);
      if (n == "unaliased_typ")
	return Value (type_index_cst (unalias (b.type)), bt.int_);
      if (n == "indirections")
	return Value (build_int_cst (unsigned_char_type_node, ind), bt.u8);
      if (n == "attributes")
	return attribute_array (fc, b.field ? b.field->attrs : nullptr, loc);
    }
  if (b.kind == "value")
    {
      VType *u = unalias (b.owner);
      if (n == "value")
	return Value (build_int_cst (gcc_type (u), u->en->values[b.index]),
		      b.owner);
      if (n == "attrs")
	{
	  std::vector<tree> elems;
	  for (auto &a : attr_strings (fc, *u->en->attrs[b.index]))
	    elems.push_back (build_v_string (a));
	  return make_array_from (fc, array_of (bt.string), elems);
	}
      if (n == "attributes")
	return attribute_array (fc, u->en->attrs[b.index], loc);
    }
  if (b.kind == "method")
    {
      if (n == "attrs")
	{
	  std::vector<tree> elems;
	  for (auto &a : attr_strings (fc, b.method->decl->attrs))
	    elems.push_back (build_v_string (a));
	  return make_array_from (fc, array_of (bt.string), elems);
	}
      if (n == "attributes")
	return attribute_array (fc, &b.method->decl->attrs, loc);
      /* Whether the method is public, as with the official compiler.  */
      if (n == "is_pub")
	return Value (b.method->decl->is_pub ? boolean_true_node
		      : boolean_false_node, bt.bool_);
      if (n == "return_type")
	{
	  resolve_fn (b.method);
	  return Value (type_index_cst (b.method->ret ? b.method->ret
						      : bt.void_), bt.int_);
	}
      if (n == "location")
	{
	  /* `file:line:column` of the method's name, its column counted
	     from 0, as with the official compiler.  */
	  expanded_location xl = expand_location (b.method->decl->loc);
	  std::string where = std::string (xl.file ? xl.file : "") + ":"
			      + std::to_string (xl.line) + ":"
			      + std::to_string (xl.column > 0 ? xl.column - 1
						: 0);
	  return Value (build_v_string (where), bt.string);
	}
      /* method.params, as V's documentation has it, is method.args.  */
      if (n == "args" || n == "params")
	{
	  VType *pt = builtin_struct ("FunctionParam");
	  if (!pt)
	    return error_value ();
	  resolve_fn (b.method);
	  std::vector<tree> elems;
	  for (size_t i = 0; i < b.method->params.size (); i++)
	    {
	      FnCtx::ComptimeBinding pb;
	      pb.kind = "param";
	      pb.type = b.method->params[i];
	      pb.str = b.method->param_names[i];
	      pb.index = (int) i;
	      elems.push_back (reflected_struct (fc, pb, pt, loc).t);
	    }
	  return make_array_from (fc, array_of (pt), elems);
	}
    }
  /* The variable of `$for attr in x.attributes`, as a VAttribute: its
     argument a string known at compile time, as its name is, as with the
     official compiler.  */
  if (b.kind == "attr" && b.attr && n == "arg")
    return Value (build_v_string (b.attr->arg), bt.string);
  if (b.kind == "attr" && b.attr && n == "has_arg")
    return Value (build_bool (b.attr->has_arg), bt.bool_);
  if (b.kind == "attr" && b.attr && n == "kind")
    {
      Value r = reflected_attribute (fc, b.attr, loc);
      if (!r.ok ())
	return r;
      VType *u = unalias (r.type);
      for (auto &f : u->st->fields)
	if (f.name == n)
	  return Value (build3 (COMPONENT_REF, TREE_TYPE (f.field),
				save_to_tmp (fc, r.t), f.field, NULL_TREE),
			f.type);
    }
  if (n == "typ" || n == "type")
    return Value (type_index_cst (b.type), bt.int_);
  if (!quiet)
    error_at (loc, "unknown compile-time property %qs", n.c_str ());
  return error_value ();
}


/* field.name, m.name, e.value, ...  */

/* The field NAME of OBJ that obj.$(field.name) names.  The official V
   compiler lets code write any field that it names so, as generic
   decoders do through a mutable value; and through an immutable one too,
   which gvc refuses but with -fv-issue-compatible.  STORE: the place is only
   stored to as a whole.  */

static Value
comptime_field (FnCtx &fc, Value obj, const std::string &name,
		location_t loc, bool store)
{
  Value r = field_access (fc, obj, name, loc);
  if (r.ok () && store && r.through_union == 1)
    r.through_union = 0;
  else if (r.ok () && !union_read_ok (fc, r, loc))
    return error_value ();
  if (r.ok () && r.lvalue && (obj.is_mut || flag_v_issue_compatible))
    {
      VType *u = unalias (obj.type);
      while (u->kind == TK_PTR && u->elem)
	u = unalias (u->elem);
      /* Of a struct that another module gave, the code changes what it could
	 change by the name, as that module may rely on the rest.  */
      if (flag_v_issue_compatible || u->kind != TK_STRUCT || u->is_c
	  || may_use_private (fc, u->mod))
	r.is_mut = true;
      else
	for (const FieldInfo &f : u->st->fields)
	  if (f.name == name && !f.is_pub && !f.is_global)
	    r.is_mut = false;
    }
  return r;
}

Value
lower_comptime_selector (FnCtx &fc, Expr *e, VType *expected)
{
  (void) expected;
  bool store = fc.union_store;
  fc.union_store = false;
  if (e->kind == E_COMPTIME_SELECTOR)
    {
      /* obj.$(field.name) / obj.$method  */
      const FnCtx::ComptimeBinding *method = nullptr;
      if (!e->b)
	{
	  auto it = fc.ct.find (e->name);
	  if (it != fc.ct.end () && it->second.kind == "method")
	    method = &it->second;
	  /* As in a call, $method is the method of the loop whatever its
	     variable is named.  */
	  else if (it == fc.ct.end () && e->name == "method")
	    for (auto &kv : fc.ct)
	      if (kv.second.kind == "method")
		method = &kv.second;
	}
      if (method)
	{
	  /* T.$method: the method as a value of the receiver and the
	     parameters, as T.name is; obj.$method: bound to OBJ, as obj.name
	     is, as V's documentation has it.  */
	  Expr *s = new Expr ();
	  s->kind = E_SELECTOR;
	  s->a = e->a;
	  s->name = method->str;
	  s->loc = e->loc;
	  return lower_expr (fc, s, expected);
	}
      /* obj.$(method.name) and obj.$(method), the method as a value.  */
      Expr *by = e->b;
      while (by && by->kind == E_PAREN)
	by = by->a;
      if (by && by->kind == E_SELECTOR && by->name == "name")
	by = by->a;
      if (by && by->kind == E_IDENT && fc.ct.count (by->name)
	  && fc.ct[by->name].kind == "method")
	{
	  Expr *s = new Expr ();
	  s->kind = E_SELECTOR;
	  s->a = e->a;
	  s->name = fc.ct[by->name].str;
	  s->loc = e->loc;
	  return lower_expr (fc, s, expected);
	}
      Value obj = lower_lvalue (fc, e->a);
      if (!obj.ok ())
	return obj;
      std::string name;
      if (e->b)
	{
	  if (e->b->kind == E_SELECTOR && e->b->a->kind == E_IDENT
	      && fc.ct.count (e->b->a->name))
	    name = fc.ct[e->b->a->name].str;
	  else if (e->b->kind == E_STRING)
	    name = e->b->name;
	  else
	    {
	      error_at (e->loc, "%<$(...)%> needs a compile-time name");
	      return error_value ();
	    }
	  return comptime_field (fc, obj, name, e->loc, store);
	}
      if (fc.ct.count (e->name))
	{
	  name = fc.ct[e->name].str;
	  return comptime_field (fc, obj, name, e->loc, store);
	}
      error_at (e->loc, "unknown compile-time selector");
      return error_value ();
    }
  return comptime_property (fc, fc.ct[e->a->name], e->name, e->loc, false);
}

/* ---------------------------------------------------------------------
   $calls  */

static bool
read_whole_file (const std::string &path, std::string &out)
{
  FILE *f = fopen (path.c_str (), "rb");
  if (!f)
    return false;
  char buf[65536];
  size_t n;
  while ((n = fread (buf, 1, sizeof buf, f)) > 0)
    out.append (buf, n);
  fclose (f);
  return true;
}

static bool
string_arg (Expr *a, std::string &out)
{
  if (a && a->kind == E_STRING)
    {
      out = a->name;
      return true;
    }
  return false;
}

Value
lower_comptime_call (FnCtx &fc, Expr *e, VType *expected)
{
  const std::string &n = e->name;
  if (n == "embed_file")
    {
      std::string path;
      if (e->args.empty ()
	  || (!string_arg (e->args[0], path)
	      && !comptime_string (fc, e->args[0], path)))
	{
	  error_at (e->loc, "%<$embed_file%> needs a compile-time string "
			    "path");
	  return error_value ();
	}
      expand_at_path (fc, e, path);
      std::string full = path;
      if (path.empty () || path[0] != '/')
	{
	  std::string f = loc_file (e->loc);
	  size_t sl = f.rfind ('/');
	  full = (sl == std::string::npos ? std::string (".") : f.substr (0, sl))
		 + "/" + path;
	}
      std::string data;
      if (!read_whole_file (full, data))
	{
	  error_at (e->loc, "cannot embed %qs: file not found", full.c_str ());
	  return error_value ();
	}
      VType *edt = comp.builtin && comp.builtin->types.count ("EmbedFileData")
		   ? comp.builtin->types["EmbedFileData"] : nullptr;
      if (!edt)
	{
	  error_at (e->loc, "the builtin module has no EmbedFileData");
	  return error_value ();
	}
      resolve_struct (edt);
      complete_struct (edt);
      vec<constructor_elt, va_gc> *ce = NULL;
      for (auto &f : edt->st->fields)
	{
	  if (f.name == "path")
	    CONSTRUCTOR_APPEND_ELT (ce, f.field, build_v_string (full));
	  else if (f.name == "len")
	    CONSTRUCTOR_APPEND_ELT (ce, f.field, isize_cst (data.size ()));
	  else if (f.name == "content")
	    CONSTRUCTOR_APPEND_ELT (ce, f.field, build_v_string (data));
	}
      return Value (build_constructor (gcc_type (edt), ce), edt);
    }
  if (n == "env")
    {
      std::string var;
      if (e->args.empty () || !string_arg (e->args[0], var))
	{
	  error_at (e->loc, "%<$env%> needs a string literal");
	  return error_value ();
	}
      const char *v = getenv (var.c_str ());
      return Value (build_v_string (v ? v : ""), bt.string);
    }
  if (n == "d")
    {
      std::string var;
      if (e->args.size () != 2 || !string_arg (e->args[0], var))
	{
	  error_at (e->loc, "%<$d%> needs a name and a default value");
	  return error_value ();
	}
      auto it = opts.defines.find (var);
      Expr *def = e->args[1];
      if (it == opts.defines.end ())
	return lower_expr (fc, def, expected);
      const std::string &val = it->second;
      switch (def->kind)
	{
	case E_STRING:
	  return Value (build_v_string (val), bt.string);
	case E_BOOL:
	  return Value (build_bool (val == "true" || val == "1"), bt.bool_);
	case E_INT:
	  {
	    Expr tmp, neg;
	    tmp.kind = E_INT;
	    tmp.name = val;
	    tmp.loc = e->loc;
	    if (!val.empty () && val[0] == '-')
	      {
		tmp.name = val.substr (1);
		neg.kind = E_PREFIX;
		neg.op = T_MINUS;
		neg.a = &tmp;
		neg.loc = e->loc;
		return lower_expr (fc, &neg, expected ? expected : bt.int_);
	      }
	    return lower_expr (fc, &tmp, expected ? expected : bt.int_);
	  }
	case E_FLOAT:
	  {
	    Expr tmp, neg;
	    tmp.kind = E_FLOAT;
	    tmp.name = val;
	    tmp.loc = e->loc;
	    if (!val.empty () && val[0] == '-')
	      {
		tmp.name = val.substr (1);
		neg.kind = E_PREFIX;
		neg.op = T_MINUS;
		neg.a = &tmp;
		neg.loc = e->loc;
		return lower_expr (fc, &neg, expected ? expected : bt.f64);
	      }
	    return lower_expr (fc, &tmp, expected ? expected : bt.f64);
	  }
	case E_CHAR:
	  {
	    Expr tmp;
	    tmp.kind = E_CHAR;
	    tmp.name = val;
	    tmp.loc = e->loc;
	    return lower_expr (fc, &tmp, expected);
	  }
	default:
	  return lower_expr (fc, def, expected);
	}
    }
  if (n == "compile_error" || n == "compile_warn")
    {
      std::string msg;
      if (!e->args.empty ())
	string_arg (e->args[0], msg);
      if (n == "compile_error")
	error_at (e->loc, "%s", msg.c_str ());
      else
	warning_at (e->loc, 0, "%s", msg.c_str ());
      return Value (build_empty_stmt (e->loc), bt.void_);
    }
  if (n == "res")
    {
      if (!fc.fndecl || !fc.fn)
	{
	  error_at (e->loc, "%<$res%> outside of a function");
	  return error_value ();
	}
      /* As with the official compiler: elsewhere there is none yet.  */
      if (!fc.in_defer)
	{
	  error_at (e->loc, "%<$res%> can only be used in %<defer%> blocks");
	  return error_value ();
	}
      tree res = DECL_RESULT (fc.fndecl);
      VType *rt_ = fc.ret;
      if (rt_ && (rt_->kind == TK_OPTION || rt_->kind == TK_RESULT))
	{
	  res = build3 (COMPONENT_REF, TREE_TYPE (TYPE_FIELDS
						  (TREE_TYPE (res))), res,
			TYPE_FIELDS (TREE_TYPE (res)), NULL_TREE);
	  error_at (e->loc, "%<$res%> is not supported for functions "
			    "returning options or results");
	  return error_value ();
	}
      if (!e->args.empty ())
	{
	  bool ok = true;
	  TypeCtx ctx = fc.tctx ();
	  long long idx = const_int_value (e->args[0], ctx, &ok);
	  VType *tt = unalias (rt_);
	  if (!ok || tt->kind != TK_TUPLE || idx < 0
	      || idx >= (long long) tt->elems.size ())
	    {
	      error_at (e->loc, "invalid %<$res%> index");
	      return error_value ();
	    }
	  tree f = TYPE_FIELDS (TREE_TYPE (res));
	  for (long long i = 0; i < idx; i++)
	    f = DECL_CHAIN (f);
	  return Value (build3 (COMPONENT_REF, TREE_TYPE (f), res, f,
				NULL_TREE), tt->elems[idx]);
	}
      return Value (res, rt_);
    }
  if (n == "zero" || n == "new")
    {
      if (e->args.size () != 1)
	{
	  error_at (e->loc, "%<$%s%> needs a type", n.c_str ());
	  return error_value ();
	}
      VType *t = typeof_meta_type (fc, e->args[0]);
      /* `$zero([]T{})`: of the type of the initializer, as with the
	 official compiler.  */
      Expr *a0 = e->args[0];
      if (!t && (a0->kind == E_ARRAY_INIT || a0->kind == E_STRUCT_INIT)
	  && a0->type)
	{
	  t = fc.resolve (a0->type);
	  if (is_error (t))
	    return error_value ();
	}
      if (!t && (!is_type_expr (fc, e->args[0], &t) || !t))
	{
	  error_at (e->loc, "%<$%s%> needs a type", n.c_str ());
	  return error_value ();
	}
      Value z;
      /* The defaults of a struct's fields, also in each element of a
	 fixed array of structs.  */
      VType *base = unalias (t);
      while (base->kind == TK_FIXED)
	base = unalias (base->elem);
      if (base->kind == TK_STRUCT && !base->is_c)
	{
	  Expr fake;
	  fake.kind = E_STRUCT_INIT;
	  fake.loc = e->loc;
	  /* As V's documentation has it, also without the fields that are
	     required.  */
	  bool saved = fc.type_zero;
	  fc.type_zero = true;
	  z = lower_struct_init (fc, &fake, t);
	  fc.type_zero = saved;
	}
      else
	{
	  std::string field;
	  const char *kind = fc.unsafe_depth > 0 || fc.discard ? nullptr
			     : null_in_zero (t, &field, false);
	  if (kind
	      && unsafe_rule (fc, e->loc, Upstream::none, "the zero value of "
			      "%qs holds a null %s, which is only allowed in "
			      "%<unsafe%> code", type_name (t).c_str (),
			      kind))
	    return error_value ();
	  z = zero_val (t);
	}
      if (n == "zero")
	return z;
      return heap_box (fc, z);
    }
  if (n == "comptime")
    return ctfe_lower_call (fc, e, expected);
  if (n == "pkgconfig")
    return Value (boolean_false_node, bt.bool_);
  if (n == "dbg")
    {
      warning_at (e->loc, 0, "%<$dbg%> is ignored: gvc has no V debugger; "
		  "debug the program with gdb instead");
      return Value (build_empty_stmt (e->loc), bt.void_);
    }
  if (n == "tmpl")
    {
      std::string path;
      if (e->args.size () != 1
	  || (!string_arg (e->args[0], path)
	      && !comptime_string (fc, e->args[0], path)))
	{
	  error_at (e->loc, "%<$tmpl%> needs a compile-time string path");
	  return error_value ();
	}
      /* Relative to the source file, then to its `templates' directory.  */
      std::string f = loc_file (e->loc);
      size_t sl = f.rfind ('/');
      std::string dir = sl == std::string::npos ? std::string (".")
						 : f.substr (0, sl);
      std::string full = path;
      if (path.empty () || path[0] != '/')
	{
	  full = dir + "/" + path;
	  std::string data;
	  if (!read_whole_file (full, data)
	      && read_whole_file (dir + "/templates/" + path, data))
	    full = dir + "/templates/" + path;
	}
      std::string err;
      std::string src = compile_template (full, err);
      if (src.empty ())
	{
	  error_at (e->loc, "%s", err.c_str ());
	  return error_value ();
	}
      Expr *x = parse_expr_string (src, e->loc);
      if (!x)
	{
	  error_at (e->loc, "template %qs does not compile", full.c_str ());
	  return error_value ();
	}
      return lower_expr (fc, x, bt.string);
    }
  if (n == "html" || n == "veb")
    {
      error_at (e->loc, "%<$%s%> templates are for the modules veb and "
		"x.templating.html, which gvc does not provide", n.c_str ());
      return error_value ();
    }
  error_at (e->loc, "unknown compile-time function %<$%s%>", n.c_str ());
  return error_value ();
}


/* The value of an attribute reflection variable: a builtin VAttribute.  */

Value
reflected_attribute (FnCtx &fc, const Attr *a, location_t loc)
{
  VType *vt = comp.builtin && comp.builtin->types.count ("VAttribute")
	      ? comp.builtin->types["VAttribute"] : nullptr;
  if (!vt || !a)
    {
      error_at (loc, "attribute reflection needs builtin VAttribute");
      return error_value ();
    }
  VType *u = unalias (vt);
  resolve_struct (u);
  tree gt = gcc_type (vt);
  vec<constructor_elt, va_gc> *ce = NULL;
  int kind = 0;
  if (a->cond)
    kind = 4;
  /* `@['x']` is of the string kind, as V's documentation has it.  */
  else if (a->name_is_string || (a->has_arg && a->arg_is_string))
    kind = 1;
  else if (a->has_arg && (a->arg == "true" || a->arg == "false"))
    kind = 3;
  else if (a->has_arg && !a->arg.empty () && ISDIGIT (a->arg[0]))
    kind = 2;
  for (auto &f : u->st->fields)
    {
      tree v;
      if (f.name == "name")
	v = build_v_string (a->name);
      else if (f.name == "has_arg")
	v = build_bool (a->has_arg);
      else if (f.name == "arg")
	v = build_v_string (a->arg);
      else if (f.name == "kind")
	v = build_int_cst (gcc_type (f.type), kind);
      else
	continue;
      CONSTRUCTOR_APPEND_ELT (ce, f.field, v);
    }
  (void) fc;
  return Value (build_constructor (gt, ce), vt);
}

} // namespace vfe
