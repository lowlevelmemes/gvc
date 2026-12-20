/* v-check.cc -- Checks of declarations that do not depend on their uses.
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

/* The rest of the front end resolves a declaration where something uses it,
   and so says nothing about one that nothing does.  As with the official
   compiler, what is wrong with a declaration of the module that is compiled
   is an error either way.  */

#include "v-system.h"
#include "v-lower.h"

namespace vfe {

namespace {

/* Where a type is written, as far as it matters for which may be.  */

enum Place
{
  P_PART,		/* Of another type, which any may be.  */
  P_FIELD,
  P_PARAM,
  P_RESULT,
  P_VARIANT,
  P_ALIAS,
  P_MAP_VALUE
};

struct DeclChecker
{
  Module *m = nullptr;
  FileUnit *fu = nullptr;
  /* The type parameters of the declaration.  */
  std::set<std::string> params;
  TypeCtx ctx;
  /* Whether types are wrong in a way that the rest cannot go on with.  */
  bool broken = false;

  VType *named (TypeRef *t);
  void type (TypeRef *t, Place place);
  void generic_params (const std::vector<std::string> &names, location_t loc);
  void attributes (const Attrs &attrs);
  void fields (StructDecl *sd, VType *t);
  void struct_decl (StructDecl *sd);
  void interface_decl (InterfaceDecl *id);
  void type_decl (TypeDecl *td);
  bool local_p (TypeRef *t);
  void receiver (FnDecl *fd);
  void method (FnDecl *fd, VType *recv);
  void operator_method (FnDecl *fd, VType *recv);
  void fn_decl (FnDecl *fd);
  void type_name (Decl *d, const char *what);
  void imports ();
};

/* What kind of generic type T is, for messages.  */

const char *
generic_kind (VType *t)
{
  switch (t->kind)
    {
    case TK_STRUCT: return t->st && t->st->is_union ? "union" : "struct";
    case TK_IFACE: return "interface";
    case TK_SUM: return "sumtype";
    default: return "alias";
    }
}

bool
name_is (TypeRef *t, const char *name)
{
  return t && t->kind == TR_NAME && t->mod.empty () && t->args.empty ()
	 && t->name == name;
}

/* The type that the name T is of, or null if it is of none, or of a type
   parameter.  */

VType *
DeclChecker::named (TypeRef *t)
{
  if (!t || t->kind != TR_NAME || t->mod == "C"
      || (t->mod.empty () && params.count (t->name)))
    return nullptr;
  return lookup_type_name (t->mod, t->name, ctx, t->loc, true);
}

/* Check T, written in PLACE.  */

void
DeclChecker::type (TypeRef *t, Place place)
{
  if (!t)
    return;
  switch (t->kind)
    {
    case TR_NAME:
      {
	if (name_is (t, "none") && place != P_PART && place != P_RESULT)
	  {
	    if (place == P_ALIAS)
	      error_at (t->loc, "cannot create a type alias of %<none%> as it "
			"is a value");
	    else if (place == P_VARIANT)
	      error_at (t->loc, "named sum type cannot have none as its "
			"variant");
	    else
	      error_at (t->loc, "cannot use %<none%> as %s type",
			place == P_PARAM ? "parameter" : "field");
	    return;
	  }
	VType *b = named (t);
	/* The names in a generic declaration are looked up only with the types
	   that its parameters stand for, so here too.  */
	if (!b && !params.empty () && t->mod != "C"
	    && !(t->mod.empty () && params.count (t->name)))
	  lookup_type_name (t->mod, t->name, ctx, t->loc);
	/* An interface takes them from what it is in, where that is one that
	   refuse_bare_iface takes.  */
	if (b && b->is_generic_template && t->args.empty ()
	    && b->kind != TK_IFACE)
	    {
	      error_at (t->loc, "%qs type is generic %s, must specify the "
			"generic type names, e.g. %<%s[int]%>",
			t->name.c_str (), generic_kind (b), t->name.c_str ());
	      broken = true;
	    }
	for (TypeRef *a : t->args)
	  type (a, P_PART);
	return;
      }
    case TR_OPTION:
    case TR_RESULT:
      {
	bool option = t->kind == TR_OPTION;
	if (t->elem && t->elem->kind == t->kind)
	  error_at (t->loc, "nested %s type %qs is not supported",
		    option ? "option" : "result",
		    typeref_to_string (t).c_str ());
	else if (t->elem
		 && (t->elem->kind == TR_OPTION || t->elem->kind == TR_RESULT))
	  error_at (t->loc, "the type must be Option or Result");
	else if (VType *b = option ? named (t->elem) : nullptr)
	  if (b->kind == TK_ALIAS && !b->is_generic_template)
	    {
	      resolve_alias (b);
	      if (b->elem && b->elem->kind == TK_OPTION)
		error_at (t->loc, "cannot use double options: %qs is an "
			  "option already", t->elem->name.c_str ());
	    }
	if (!option)
	  switch (place)
	    {
	    case P_PARAM:
	      error_at (t->loc, "result type arguments are not supported");
	      break;
	    case P_FIELD:
	      error_at (t->loc, "struct field does not support storing a "
			"result");
	      break;
	    case P_VARIANT:
	      error_at (t->loc, "sum type cannot hold a Result type");
	      break;
	    case P_ALIAS:
	      error_at (t->loc, "cannot make an alias of Result type");
	      break;
	    case P_MAP_VALUE:
	      error_at (t->loc, "cannot use Result type as map value type");
	      break;
	    default:
	      break;
	    }
	type (t->elem, place == P_RESULT ? P_RESULT : P_PART);
	return;
      }
    case TR_MAP:
      type (t->elem, P_PART);
      type (t->elem2, P_MAP_VALUE);
      return;
    case TR_TUPLE:
      if (place == P_FIELD)
	error_at (t->loc, "cannot use multi return as field type");
      for (TypeRef *a : t->args)
	{
	  if (place == P_RESULT && t->args.size () > 1 && name_is (a, "IError"))
	    error_at (a->loc, "type %<IError%> cannot be used in multi-return, "
		      "return an Option instead");
	  type (a, P_PART);
	}
      return;
    case TR_FN:
      if (!t->sig)
	return;
      for (const Param &p : t->sig->params)
	{
	  if (p.is_variadic && (p.is_mut || p.is_shared))
	    error_at (p.loc != UNKNOWN_LOCATION ? p.loc : t->loc,
		      "variadic arguments cannot be %<mut%>, %<shared%> or "
		      "%<atomic%>");
	  type (p.type, P_PARAM);
	}
      type (t->sig->ret, P_RESULT);
      return;
    case TR_ANON_STRUCT:
    case TR_ANON_UNION:
      if (t->anon)
	fields (t->anon, nullptr);
      return;
    default:
      type (t->elem, P_PART);
      return;
    }
}

/* Check the type parameters NAMES of the declaration at LOC.  */

void
DeclChecker::generic_params (const std::vector<std::string> &names,
			     location_t loc)
{
  std::set<std::string> seen;
  for (const std::string &n : names)
    {
      if (!seen.insert (n).second)
	error_at (loc, "duplicated generic parameter %qs", n.c_str ());
      else if (!ISUPPER (n[0]))
	error_at (loc, "generic parameter needs to be uppercase, not %qs",
		  n.c_str ());
      else if (n.size () > 1)
	error_at (loc, "generic parameter name needs to be exactly one letter, "
		  "not %qs", n.c_str ());
    }
  if (names.size () > 9)
    error_at (loc, "cannot have more than 9 generic parameters");
}

/* Report those of ATTRS that are given twice.  Those with a schema say
   themselves whether they may be.  */

void
DeclChecker::attributes (const Attrs &attrs)
{
  std::set<std::string> seen;
  for (const Attr &a : attrs)
    if (a.name != "if" && !seen.insert (a.name).second
	&& !attribute_schema (m, fu, a.name))
      error_at (a.loc, "duplicate attribute %qs", a.name.c_str ());
}

/* Check the fields of SD, which declares T, or an anonymous struct if T is
   null.  */

void
DeclChecker::fields (StructDecl *sd, VType *t)
{
  std::set<std::string> seen, embedded;
  std::set<VType *> embeds;
  for (const FieldDecl &f : sd->fields)
    {
      attributes (f.attrs);
      if (f.is_embed)
	{
	  VType *et = named (f.type);
	  if (et && !embeds.insert (et).second && f.type->args.empty ())
	    error_at (f.loc, "cannot embed %qs more than once",
		      f.name.c_str ());
	  else if (!embedded.insert (f.name).second)
	    error_at (f.loc, "duplicate field %qs", f.name.c_str ());
	  if (et && et->kind == TK_ALIAS && !et->is_generic_template)
	    {
	      resolve_alias (et);
	      VType *u = et->elem && !is_error (et->elem) ? unalias (et)
							  : nullptr;
	      if (u && (is_numeric (u) || u->kind == TK_STRING
			|| u->kind == TK_BOOL || u->kind == TK_ENUM
			|| u->kind == TK_ARRAY || u->kind == TK_FIXED
			|| u->kind == TK_MAP))
		error_at (f.loc, "%qs (alias of %qs) is not a struct",
			  et->name.c_str (), u->name.c_str ());
	    }
	}
      else if (!seen.insert (f.name).second)
	error_at (f.loc, "field name %qs duplicate", f.name.c_str ());
      type (f.type, P_FIELD);
      /* A field that is called as the method is.  */
      if (t && !f.is_embed && t->methods.count (f.name) && f.type)
	{
	  VType *ft = named (f.type);
	  if (ft && ft->kind == TK_ALIAS && !ft->is_generic_template)
	    resolve_alias (ft);
	  if (f.type->kind == TR_FN
	      || (ft && ft->kind == TK_ALIAS && ft->elem
		  && unalias (ft)->kind == TK_FN))
	    error_at (f.loc, "type %qs has both field and method named %qs",
		      sd->name.c_str (), f.name.c_str ());
	}
    }
}

void
DeclChecker::struct_decl (StructDecl *sd)
{
  if (sd->is_c)
    return;
  if (find_attr (sd->attrs, "typedef"))
    error_at (sd->loc, "%<typedef%> attribute can only be used with C "
	      "structs");
  generic_params (sd->generic_params, sd->loc);
  auto it = m->types.find (sd->name);
  VType *t = it != m->types.end () && it->second->decl == sd ? it->second
							      : nullptr;
  fields (sd, t);
  if (!t || t->kind != TK_STRUCT || broken)
    return;
  int errors = errorcount;
  if (!t->is_generic_template)
    {
      resolve_struct (t);
      if (errorcount == errors)
	complete_struct (t);
    }
  for (TypeRef *r : sd->implements)
    {
      VType *b = named (r);
      if (b && b->kind == TK_IFACE && b->is_generic_template
	  && r->args.empty ())
	{
	  error_at (r->loc, "missing generic type on %qs", r->name.c_str ());
	  continue;
	}
      VType *i = resolve_type (r, ctx);
      if (is_error (i))
	continue;
      if (unalias (i)->kind != TK_IFACE)
	error_at (r->loc, "%qs is not an interface type", i->name.c_str ());
      else if (!t->is_generic_template && errorcount == errors)
	{
	  std::string why;
	  if (!type_implements (t, i, &why) && !type_implements (ptr_to (t), i))
	    error_at (r->loc, "%qs does not implement interface %qs%s%s",
		      t->name.c_str (), i->name.c_str (),
		      why.empty () ? "" : ": ", why.c_str ());
	}
    }
}

/* How deep the interface T embeds others.  */

int
embedding_depth (VType *t, std::set<VType *> &path)
{
  if (!path.insert (t).second)
    return 0;
  int n = 0;
  for (VType *e : t->iface->embeds)
    n = std::max (n, 1 + embedding_depth (e, path));
  path.erase (t);
  return n;
}

void
DeclChecker::interface_decl (InterfaceDecl *id)
{
  generic_params (id->generic_params, id->loc);
  auto it = m->types.find (id->name);
  VType *t = it != m->types.end () && it->second->decl == id ? it->second
							      : nullptr;
  std::set<std::string> seen, methods;
  for (const FnDecl *f : id->methods)
    {
      if (!methods.insert (f->name).second)
	error_at (f->loc, "duplicate method %qs", f->name.c_str ());
      if (!f->generic_params.empty ())
	{
	  if (id->generic_params.empty ())
	    error_at (f->loc, "non-generic interface %qs cannot define a "
		      "generic method", id->name.c_str ());
	  else
	    error_at (f->loc, "no need to add generic type names in generic "
		      "interface%'s method");
	  broken = true;
	}
      for (const Attr &a : f->attrs)
	if (a.name != "unsafe")
	  {
	    error_at (a.loc, "only %<@[unsafe]%> is supported before an "
		      "interface method");
	    break;
	  }
      for (const Param &p : f->sig.params)
	type (p.type, P_PARAM);
      type (f->sig.ret, P_RESULT);
      /* An interface has methods of its own beside those that others
	 implement.  */
      if (t && t->methods.count (f->name))
	{
	  const FnInfo *own = t->methods[f->name];
	  if (own->decl && own->decl->body)
	    error_at (own->decl->loc, "interface %qs cannot implement its own "
		      "interface method %qs", id->name.c_str (),
		      f->name.c_str ());
	}
    }
  for (const FieldDecl &f : id->fields)
    {
      if (f.is_embed)
	continue;
      if (!seen.insert (f.name).second)
	error_at (f.loc, "duplicate field %qs", f.name.c_str ());
      if (methods.count (f.name) && f.type && f.type->kind == TR_FN)
	error_at (f.loc, "type %qs has both field and method named %qs",
		  id->name.c_str (), f.name.c_str ());
      if (!f.attrs.empty () && find_attr (f.attrs, "unsafe"))
	error_at (f.attrs[0].loc, "%<@[unsafe]%> applies to interface "
		  "methods");
      type (f.type, P_FIELD);
      if (t && named (f.type) == t)
	error_at (f.loc, "recursive interface fields are not allowed because "
		  "they cannot be initialised");
    }
  if (!t || t->kind != TK_IFACE || broken || t->is_generic_template)
    return;
  resolve_iface (t);
  std::set<VType *> path;
  if (embedding_depth (t, path) > 100)
    error_at (id->loc, "too many interface embedding levels: %d",
	      embedding_depth (t, path));
}

/* Whether T mentions the type declared by TD in itself, or in its elements,
   which WHAT then names.  */

bool
alias_in_itself (DeclChecker &c, TypeRef *t, TypeDecl *td, const char **what)
{
  auto is = [&] (TypeRef *x) {
    while (x && x->kind == TR_PTR)
      x = x->elem;
    VType *b = c.named (x);
    return b && b->decl == td;
  };
  switch (t->kind)
    {
    case TR_ARRAY:
      *what = "array";
      return is (t->elem);
    case TR_FIXED:
      *what = "fixed array";
      return is (t->elem);
    case TR_MAP:
      *what = is (t->elem) ? "map key" : "map value";
      return is (t->elem) || is (t->elem2);
    default:
      return false;
    }
}

void
DeclChecker::type_decl (TypeDecl *td)
{
  if (td->is_c || td->variants.empty ())
    return;
  generic_params (td->generic_params, td->loc);
  auto it = m->types.find (td->name);
  VType *t = it != m->types.end () && it->second->decl == td ? it->second
							      : nullptr;
  if (!td->is_sum)
    {
      TypeRef *r = td->variants[0];
      if (!r)
	return;
      /* An alias of itself, maybe through others.  */
      std::set<VType *> chain;
      for (VType *x = named (r); x && x->kind == TK_ALIAS && x->decl;)
	{
	  if (x->decl == td)
	    {
	      if (chain.empty ())
		error_at (td->loc, "a type alias cannot refer to itself: %qs",
			  td->name.c_str ());
	      else
		error_at (td->loc, "alias %qs forms a cycle through %qs",
			  td->name.c_str (), r->name.c_str ());
	      broken = true;
	      return;
	    }
	  if (!chain.insert (x).second)
	    return;
	  TypeDecl *xd = static_cast<TypeDecl *> (x->decl);
	  if (xd->variants.empty () || !xd->variants[0]
	      || xd->variants[0]->kind != TR_NAME
	      || xd->variants[0]->mod == "C")
	    break;
	  TypeCtx xc;
	  xc.mod = x->mod;
	  xc.file = xd->file;
	  x = lookup_type_name (xd->variants[0]->mod, xd->variants[0]->name,
				xc, xd->loc, true);
	}
      const char *what = nullptr;
      if (alias_in_itself (*this, r, td, &what))
	{
	  error_at (td->loc, "recursive declarations of aliases are not "
		    "allowed: the alias %qs is used in the %s",
		    td->name.c_str (), what);
	  broken = true;
	  return;
	}
      if (r->kind == TR_FN && r->sig)
	{
	  auto own = [&] (TypeRef *x) {
	    VType *b = named (x);
	    return b && b->decl == td;
	  };
	  for (const Param &p : r->sig->params)
	    if (own (p.type))
	      {
		error_at (p.type->loc, "%qs cannot be a parameter as it "
			  "references the fntype", td->name.c_str ());
		broken = true;
	      }
	  if (own (r->sig->ret))
	    {
	      error_at (r->sig->ret->loc, "%qs cannot be a return type as it "
			"references the fntype", td->name.c_str ());
	      broken = true;
	    }
	  if (broken)
	    return;
	}
      type (r, P_ALIAS);
      if (VType *b = named (r))
	if (b->kind == TK_ALIAS && !b->is_generic_template && !broken)
	  {
	    resolve_alias (b);
	    if (b->elem && b->elem->kind == TK_FN)
	      error_at (r->loc, "type %qs is an alias, use the original alias "
			"type %qs instead", b->name.c_str (),
			b->elem->name.c_str ());
	  }
      if (t && !broken && !t->is_generic_template)
	resolve_alias (t);
      return;
    }
  bool own = false;
  for (TypeRef *r : td->variants)
    if (r)
      {
	VType *b = named (r);
	if (b && b->decl == td)
	  {
	    error_at (r->loc, "sum type cannot hold itself");
	    own = true;
	  }
	type (r, P_VARIANT);
      }
  if (own)
    broken = true;
  if (!t || broken || t->is_generic_template)
    return;
  int errors = errorcount;
  const std::vector<VType *> &vs = sum_variants (t);
  if (td->variant_names.empty ())
    for (size_t i = 0; i < vs.size (); i++)
      for (size_t k = 0; k < i; k++)
	if (vs[i] == vs[k] && !is_error (vs[i]))
	  {
	    error_at (td->variants[i] ? td->variants[i]->loc : td->loc,
		      "sum type %qs cannot hold the type %qs more than once",
		      td->name.c_str (), vs[i]->name.c_str ());
	    break;
	  }
  if (errorcount == errors)
    gcc_type (t);
}

/* Whether T is a type of this module, or of elements of one.  */

bool
DeclChecker::local_p (TypeRef *t)
{
  while (t && t->kind == TR_PTR)
    t = t->elem;
  if (!t)
    return false;
  if (t->kind == TR_ARRAY)
    return local_p (t->elem);
  if (t->kind == TR_MAP)
    return local_p (t->elem2);
  if (t->kind != TR_NAME)
    return false;
  if (t->mod == "C")
    return true;
  VType *b = named (t);
  return b && b->decl && b->mod == m;
}

/* Check the receiver of the method FD, and what depends on its type.  */

void
DeclChecker::receiver (FnDecl *fd)
{
  TypeRef *r = fd->receiver.type;
  location_t loc = r && r->loc != UNKNOWN_LOCATION ? r->loc : fd->loc;
  while (r && r->kind == TR_PTR)
    r = r->elem;
  if (!r)
    return;
  if (r->kind == TR_OPTION)
    {
      error_at (loc, "option types cannot have methods");
      return;
    }
  if (r->kind == TR_TUPLE)
    {
      error_at (loc, "cannot define method on multi-value");
      return;
    }
  if (r->kind == TR_ARRAY && fd->name == "map")
    {
      error_at (fd->loc, "method overrides built-in array method");
      return;
    }
  VType *b = named (r);
  bool kept = r->kind == TR_NAME && (r->mod == "C" || !b);
  if (!kept && !local_p (r)
      && (r->kind == TR_NAME ? !b->decl || (b->mod && b->mod != m)
	  : r->kind != TR_ANON_STRUCT))
    {
      std::string n = typeref_to_string (r);
      error_at (loc, "cannot define new methods on non-local type %qs; "
		"define an alias and use that instead like "
		"%<type AliasName = %s%>", n.c_str (), n.c_str ());
      return;
    }
  if (b && b->is_generic_template && r->args.empty ())
    {
      error_at (loc, "generic %s %qs in fn declaration must specify the "
		"generic type names, e.g. %<%s[T]%>", generic_kind (b),
		r->name.c_str (), r->name.c_str ());
      broken = true;
      return;
    }
  if (b)
    method (fd, b);
}

/* Check the method FD of the type RECV.  */

void
DeclChecker::method (FnDecl *fd, VType *recv)
{
  if (recv->kind == TK_ENUM && recv->en->is_flag)
    for (const char *n : { "has", "all", "clear", "toggle", "set_all",
			   "clear_all" })
      if (fd->name == n)
	error_at (fd->loc, "duplicate method %qs: every flag enum has one",
		  n);
  if (fd->is_operator)
    {
      operator_method (fd, recv);
      return;
    }
  if (fd->name == "str")
    {
      if (!fd->sig.params.empty ())
	error_at (fd->loc, "%<.str()%> methods should have 0 arguments");
      VType *rt_ = fd->sig.ret && fd->sig.ret->kind == TR_NAME
		   ? named (fd->sig.ret) : nullptr;
      if (rt_ && rt_->kind == TK_ALIAS)
	resolve_alias (rt_);
      if (!rt_ || unalias (rt_)->kind != TK_STRING)
	error_at (fd->loc, "%<.str()%> methods should return %<string%>");
    }
  if (fd->name == "free")
    {
      if (!fd->sig.params.empty ())
	error_at (fd->loc, "%<.free()%> methods should have 0 arguments");
      if (fd->sig.ret)
	error_at (fd->loc, "%<.free()%> methods should not have a return "
		  "type");
    }
}

void
DeclChecker::operator_method (FnDecl *fd, VType *recv)
{
  const std::string &op = fd->name;
  if (op[0] == '[')
    return;
  if (recv->kind != TK_STRUCT && recv->kind != TK_ALIAS
      && recv->kind != TK_SUM)
    {
      error_at (fd->loc, "operator methods are only allowed for struct and "
		"type alias");
      return;
    }
  if (fd->sig.params.size () != 1)
    {
      error_at (fd->loc, "operator methods should have exactly 1 argument");
      return;
    }
  std::string a = typeref_to_string (fd->receiver.type);
  std::string b = typeref_to_string (fd->sig.params[0].type);
  bool alike = a == b;
  if (!alike && op != "**")
    {
      auto strip = [] (TypeRef *t) {
	while (t && t->kind == TR_PTR)
	  t = t->elem;
	return t;
      };
      TypeRef *pt = strip (fd->sig.params[0].type);
      if (typeref_to_string (strip (fd->receiver.type))
	  == typeref_to_string (pt))
	error_at (fd->loc, "the receiver type %qs should be the same type as "
		  "the operand %qs", a.c_str (), b.c_str ());
      else if (named (pt) != recv || pt->args.empty ())
	error_at (fd->loc, "expected %qs not %qs: both operands must be the "
		  "same type for operator overloading", a.c_str (),
		  b.c_str ());
    }
  TypeRef *ret = fd->sig.ret;
  if (ret && (ret->kind == TR_OPTION || ret->kind == TR_RESULT))
    error_at (ret->loc, "return type cannot be Option or Result");
  else if ((op == "==" || op == "<") && !name_is (ret, "bool"))
    error_at (fd->loc, "operator %qs must return %<bool%>", op.c_str ());
  else if (op != "==" && op != "<" && alike && recv->kind == TK_ALIAS
	   && !recv->is_generic_template)
    {
      resolve_alias (recv);
      VType *u = recv->elem && !is_error (recv->elem) ? unalias (recv)
						       : nullptr;
      if (u && (is_numeric (u) || u->kind == TK_STRING)
	  && typeref_to_string (ret) != a)
	error_at (fd->loc, "operator %qs methods on primitive aliases should "
		  "return %qs", op.c_str (), recv->name.c_str ());
    }
}

/* Functions of the builtin module of the official compiler that the run time
   and the compiler itself provide here.  */

const char *const builtin_functions[] = {
  "print", "println", "eprint", "eprintln", "panic", "exit", "recover",
  "copy", "isnil", "print_backtrace", "f32_abs",
  "f32_max", "f32_min", "f64_abs", "f64_max", "f64_min", "str_intp",
  nullptr
};

void
DeclChecker::fn_decl (FnDecl *fd)
{
  const Attr *exp = find_attr (fd->attrs, "export");
  if (exp && fd->is_c)
    error_at (exp->loc, "interop function cannot be exported");
  if (fd->is_c)
    {
      if (fd->body)
	error_at (fd->loc, "interop functions cannot have a body");
      return;
    }
  if (exp && !exp->has_arg)
    error_at (exp->loc, "missing argument for %<@[export]%> attribute");
  else if (exp)
    {
      bool ok = !exp->arg.empty () && !ISDIGIT (exp->arg[0]);
      for (char c : exp->arg)
	ok &= ISALNUM (c) || c == '_' || c == '$';
      if (!ok)
	error_at (exp->loc, "export name %qs should be a valid identifier "
		  "for %qs", exp->arg.c_str (), fd->name.c_str ());
      if (!fd->generic_params.empty ())
	error_at (exp->loc, "generic functions cannot be exported");
    }
  generic_params (fd->generic_params, fd->loc);
  std::set<std::string> seen;
  if (fd->is_method && fd->receiver.name != "_")
    seen.insert (fd->receiver.name);
  for (size_t i = 0; i < fd->sig.params.size (); i++)
    {
      const Param &p = fd->sig.params[i];
      location_t loc = p.loc != UNKNOWN_LOCATION ? p.loc : fd->loc;
      if (p.name.empty ())
	{
	  if (fd->body)
	    {
	      error_at (loc, "functions with type only parameters cannot have "
			"bodies");
	      break;
	    }
	}
      else if (p.name != "_" && !seen.insert (p.name).second)
	error_at (loc, "redefinition of parameter %qs", p.name.c_str ());
      if (p.is_variadic && i + 1 < fd->sig.params.size ())
	error_at (loc, "cannot use %<...%> (variadic) with non-final "
		  "parameter %qs", p.name.c_str ());
      type (p.type, P_PARAM);
    }
  type (fd->sig.ret, P_RESULT);
  if (fd->is_method)
    receiver (fd);
  bool plain = !fd->is_method && fd->static_type.empty ();
  if (plain && fd->name == "main" && m->path == "main")
    {
      if (!fd->sig.params.empty ())
	error_at (fd->loc, "function %<main%> cannot have arguments");
      if (fd->sig.ret)
	error_at (fd->loc, "function %<main%> cannot return values");
      if (!fd->body)
	error_at (fd->loc, "function %<main%> must declare a body");
    }
  if (!plain || !fd->body)
    return;
  for (const char *n : { "dump", "sizeof", "typeof", "isreftype" })
    if (fd->name == n)
      error_at (fd->loc, "cannot redefine builtin function %qs", n);
  if (m->path != "main" || fu->is_translated)
    return;
  bool known = false;
  for (const char *const *n = builtin_functions; *n; n++)
    known |= fd->name == *n;
  if (!known && comp.builtin)
    {
      auto it = comp.builtin->fns.find (fd->name);
      known = it != comp.builtin->fns.end () && it->second->decl
	      && it->second->decl->is_pub && !it->second->decl->is_c;
    }
  if (known)
    error_at (fd->loc, "cannot redefine builtin public function %qs",
	      fd->name.c_str ());
}

/* Check the name of D, a type of the kind WHAT, against those that every
   program has.  */

void
DeclChecker::type_name (Decl *d, const char *what)
{
  if (m->path != "main")
    return;
  static const std::set<std::string> other
    = { "Option", "nil", "void", "none", "map", "array", "string",
	"StrIntpData", "StrIntpType", "StrIntpMem", "StrIntpCgenData",
	"SortedMap", "DenseArray", "RuneMap", "RepIndex", "IClone" };
  bool known = other.count (d->name) || primitive_type (d->name);
  if (!known && comp.builtin && comp.builtin != m
      && d->name != "EmbedFileData")
    {
      auto it = comp.builtin->types.find (d->name);
      known = it != comp.builtin->types.end () && it->second->decl
	      && (it->second->decl->is_pub || d->name == "None__");
    }
  if (known && d->name == "IError")
    error_at (d->loc, "cannot register %s %qs, it is builtin interface type",
	      what, d->name.c_str ());
  else if (known)
    error_at (d->loc, "cannot register %s %qs, another type with this name "
	      "exists", what, d->name.c_str ());
}

/* Check what the file imports against each other and against what it
   declares.  */

void
DeclChecker::imports ()
{
  std::set<std::string> symbols;
  for (const ImportDecl &i : fu->imports)
    if (!i.all_symbols)
      for (const std::string &s : i.symbols)
	{
	  if (!symbols.insert (s).second)
	    error_at (i.loc, "cannot register symbol %qs, it was already "
		      "imported", s.c_str ());
	  auto mt = comp.modules.find (i.path);
	  if (mt == comp.modules.end () || !mt->second || mt->second == m)
	    continue;
	  Module *im = mt->second;
	  auto ty = im->types.find (s);
	  auto fn = im->fns.find (s);
	  if (ty != im->types.end () && ty->second && ty->second->decl
	      && !ty->second->is_c && !ty->second->decl->is_pub)
	    error_at (i.loc, "module %qs type %qs is private",
		      im->path.c_str (), s.c_str ());
	  else if (fn != im->fns.end () && fn->second && fn->second->decl
		   && !fn->second->decl->is_pub)
	    error_at (i.loc, "module %qs function %<%s()%> is private",
		      im->path.c_str (), s.c_str ());
	}
  if (symbols.empty ())
    return;
  for (Decl *d : fu->decls)
    {
      if (!symbols.count (d->name))
	continue;
      if (d->kind == D_FN)
	{
	  FnDecl *fd = static_cast<FnDecl *> (d);
	  if (!fd->is_c && !fd->is_method && fd->static_type.empty ())
	    error_at (d->loc, "cannot redefine imported function %qs",
		      d->name.c_str ());
	}
      else if ((d->kind == D_STRUCT && !static_cast<StructDecl *> (d)->is_c)
	       || (d->kind == D_TYPE && !static_cast<TypeDecl *> (d)->is_c)
	       || d->kind == D_ENUM || d->kind == D_INTERFACE)
	error_at (d->loc, "cannot register type %qs, this type was already "
		  "imported", d->name.c_str ());
    }
}

} // anon namespace

/* Check what the module M, of the program that is compiled, declares.  False
   if the rest of the compilation cannot go on with it.  */

bool
check_declarations (Module *m)
{
  if (m->is_vlib || m == comp.builtin)
    return true;
  bool ok = true;
  for (FileUnit *fu : m->files)
    {
      if (fu->is_translated)
	continue;
      DeclChecker f;
      f.m = m;
      f.fu = fu;
      f.ctx.mod = m;
      f.ctx.file = fu;
      f.imports ();
      for (Decl *d : fu->decls)
	{
	  DeclChecker c;
	  c.m = m;
	  c.fu = fu;
	  c.ctx = f.ctx;
	  std::map<std::string, VType *> subst;
	  auto with = [&] (const std::vector<std::string> &names) {
	    for (const std::string &n : names)
	      {
		c.params.insert (n);
		subst[n] = generic_param_type (n);
	      }
	  };
	  switch (d->kind)
	    {
	    case D_FN:
	      {
		FnDecl *fd = static_cast<FnDecl *> (d);
		with (fd->generic_params);
		if (fd->is_method)
		  for (const FnInfo *i : m->all_fns)
		    if (i->decl == fd)
		      with (i->generic_params);
		break;
	      }
	    case D_STRUCT:
	      with (static_cast<StructDecl *> (d)->generic_params);
	      break;
	    case D_INTERFACE:
	      with (static_cast<InterfaceDecl *> (d)->generic_params);
	      break;
	    case D_TYPE:
	      with (static_cast<TypeDecl *> (d)->generic_params);
	      break;
	    default:
	      break;
	    }
	  if (!subst.empty ())
	    c.ctx.subst = &subst;
	  c.attributes (d->attrs);
	  switch (d->kind)
	    {
	    case D_FN:
	      c.fn_decl (static_cast<FnDecl *> (d));
	      break;
	    case D_STRUCT:
	      {
		StructDecl *sd = static_cast<StructDecl *> (d);
		if (!sd->is_c)
		  c.type_name (d, sd->is_union ? "union" : "struct");
		c.struct_decl (sd);
		break;
	      }
	    case D_INTERFACE:
	      c.type_name (d, "interface");
	      c.interface_decl (static_cast<InterfaceDecl *> (d));
	      break;
	    case D_TYPE:
	      {
		TypeDecl *td = static_cast<TypeDecl *> (d);
		if (!td->is_c)
		  c.type_name (d, td->is_sum ? "sum type" : "alias");
		c.type_decl (td);
		break;
	      }
	    case D_ENUM:
	      c.type_name (d, "enum");
	      break;
	    case D_GLOBAL:
	      c.type (static_cast<GlobalDecl *> (d)->type, P_PART);
	      break;
	    default:
	      break;
	    }
	  ok &= !c.broken;
	}
    }
  return ok;
}

} // namespace vfe
