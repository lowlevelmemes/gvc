/* v-reflect.cc -- The tables of V's run-time reflection.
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

/* The module v.reflection of the official V compiler's library tells a
   program about its modules, types and functions.  Its tables are empty in
   the source: the compiler of a program that uses the module fills them,
   with calls of the functions that the module declares for that, when the
   program starts.  Here, those calls are written as V code, in the terms of
   that module, and compiled as functions that the initialization of the
   program calls after that of the module.  */

#include "v-system.h"
#include "stringpool.h"
#include "attribs.h"
#include "fold-const.h"
#include "gimple-expr.h"
#include "tree-iterator.h"
#include "function.h"
#include "v-lower.h"

namespace vfe {

namespace {

/* S as a string literal.  */

std::string
quoted (const std::string &s)
{
  std::string r = "'";
  for (unsigned char c : s)
    if (c < ' ' || c == '\'' || c == '\\' || c == '$' || c == 127)
      {
	char buf[8];
	snprintf (buf, sizeof buf, "\\x%02x", c);
	r += buf;
      }
    else
      r += c;
  return r + "'";
}

const char *
bool_text (bool b)
{
  return b ? "true" : "false";
}

class ReflectionWriter
{
public:
  ReflectionWriter (FnCtx &fc) : fc (fc) {}
  void write ();
  std::vector<std::string> statements;

private:
  FnCtx &fc;
  std::map<const FileUnit *, int> file_index;
  std::set<std::string> seen;
  /* The arrays, maps and lists of results that the declarations name.  */
  std::map<std::string, VType *> composites;

  std::string type_code (VType *t, bool by_ref = false);
  std::string attributes (const Attrs &as);
  std::string function (FnInfo *f);
  std::string functions (const std::vector<std::string> &items);
  std::string methods (VType *t);
  std::string struct_info (VType *t);
  void collect (VType *t);
  void collect_function (FnInfo *f);
  void type (VType *t, const std::string &name, const std::string &mod,
	     const char *kind, const std::string &info,
	     const std::string *iface_methods = nullptr);
};

/* The type T as the module has it: the index of what its references refer
   to, with their depth in bits 16 to 23, and flags for an option, a result
   and a shared type above.  BY_REF is for a `mut` parameter, which is a
   reference.  */

std::string
ReflectionWriter::type_code (VType *t, bool by_ref)
{
  unsigned HOST_WIDE_INT flags = by_ref && t && t->kind != TK_PTR ? 1 << 16 : 0;
  if (t && (t->kind == TK_OPTION || t->kind == TK_RESULT))
    {
      flags |= HOST_WIDE_INT_1U << (t->kind == TK_OPTION ? 32 : 33);
      t = t->elem;
    }
  if (t && t->kind == TK_SHARED)
    {
      flags |= HOST_WIDE_INT_1U << 36;
      t = t->elem;
    }
  while (t && t->kind == TK_PTR && t->elem)
    {
      flags += 1 << 16;
      t = t->elem;
    }
  if (t && (t->kind == TK_GENERIC || t->kind == TK_ERROR))
    return "0";
  flags |= tree_to_uhwi (fold_convert (unsigned_type_node,
				       type_index_cst (t ? t : bt.void_)));
  return std::to_string (flags);
}

std::string
ReflectionWriter::attributes (const Attrs &as)
{
  std::string r;
  for (auto &a : legacy_attrs (fc, as, true))
    {
      bool number = !a.arg.empty ();
      for (size_t i = 0; i < a.arg.size (); i++)
	if (!ISDIGIT (a.arg[i]) && !(i == 0 && a.arg[i] == '-'
				     && a.arg.size () > 1))
	  number = false;
      const char *kind = !a.has_arg ? "plain" : a.arg_is_string ? "string"
			 : a.arg == "true" || a.arg == "false" ? "bool"
			 : number ? "number" : "plain";
      r += std::string (r.empty () ? "" : ", ") + "VAttribute{name: "
	   + quoted (a.name) + ", has_arg: " + bool_text (a.has_arg)
	   + ", arg: " + quoted (a.arg) + ", kind: ." + kind + "}";
    }
  return r.empty () ? "[]VAttribute{}" : "[" + r + "]";
}

std::string
ReflectionWriter::function (FnInfo *f)
{
  FnDecl *d = f->decl;
  resolve_fn (f);
  std::string args;
  for (size_t i = 0; i < d->sig.params.size () && i < f->params.size (); i++)
    {
      const Param &p = d->sig.params[i];
      args += std::string (args.empty () ? "" : ", ") + "FunctionArg{name: "
	      + quoted (p.name) + ", typ: VType("
	      + type_code (f->params[i], p.is_mut) + "), is_mut: " + bool_text (p.is_mut) + "}";
    }
  VType *recv = !f->recv ? nullptr
		: f->recv_ptr ? ptr_to (f->recv) : f->recv;
  int line = LOCATION_LINE (d->loc);
  return "Function{mod_name: " + quoted (f->mod ? f->mod->path : "main")
	 + ", name: " + quoted (d->name) + ", attrs: " + attributes (d->attrs)
	 + ", args: " + (args.empty () ? "[]FunctionArg{}" : "[" + args + "]")
	 + ", file_idx: " + std::to_string (file_index[d->file])
	 + ", line_start: " + std::to_string (line)
	 + ", line_end: " + std::to_string (line)
	 + ", is_variadic: " + bool_text (f->variadic)
	 + ", return_typ: VType(" + type_code (f->ret ? f->ret : bt.void_)
	 + "), receiver_typ: VType(" + (recv ? type_code (recv) : "0")
	 + "), is_pub: " + bool_text (d->is_pub) + "}";
}

std::string
ReflectionWriter::functions (const std::vector<std::string> &items)
{
  std::string r;
  for (auto &i : items)
    r += (r.empty () ? "" : ", ") + i;
  return r.empty () ? "[]Function{}" : "[" + r + "]";
}

/* The methods that are declared for T.  */

std::string
ReflectionWriter::methods (VType *t)
{
  std::vector<FnInfo *> ms;
  for (auto &kv : t->methods)
    if (kv.second && kv.second->decl && !kv.second->is_generic
	&& !kv.second->is_static_method && !kv.second->decl->is_operator
	&& !kv.second->decl->is_interface_method)
      ms.push_back (kv.second);
  std::sort (ms.begin (), ms.end (), [] (FnInfo *a, FnInfo *b) {
    return a->decl->loc < b->decl->loc;
  });
  std::vector<std::string> items;
  for (FnInfo *m : ms)
    items.push_back (function (m));
  /* A method of the language here, which the official library declares.  */
  if (t->kind == TK_ARRAY && t->elem == bt.string && !t->methods.count ("join"))
    items.push_back ("Function{mod_name: 'builtin', name: 'join', attrs: "
		     "[]VAttribute{}, args: [FunctionArg{name: 'sep', typ: "
		     "VType(" + type_code (bt.string) + "), is_mut: false}], "
		     "return_typ: VType(" + type_code (bt.string)
		     + "), receiver_typ: VType(" + type_code (t)
		     + "), is_pub: true}");
  return functions (items);
}

std::string
ReflectionWriter::struct_info (VType *t)
{
  std::string fields;
  resolve_struct (t);
  if (t->st)
    for (auto &f : t->st->fields)
      fields += std::string (fields.empty () ? "" : ", ")
		+ "StructField{name: " + quoted (f.name) + ", typ: VType("
		+ type_code (f.type) + "), attrs: "
		+ attributes (f.attrs ? *f.attrs : Attrs ()) + ", is_pub: "
		+ bool_text (f.is_pub) + ", is_mut: " + bool_text (f.is_mut)
		+ "}";
  return "Struct{attrs: " + attributes (t->decl ? t->decl->attrs : Attrs ())
	 + ", fields: "
	 + (fields.empty () ? "[]StructField{}" : "[" + fields + "]") + "}";
}

void
ReflectionWriter::collect (VType *t)
{
  while (t && (t->kind == TK_OPTION || t->kind == TK_RESULT
	       || t->kind == TK_SHARED || t->kind == TK_PTR))
    t = t->elem;
  if (!t || (t->kind != TK_ARRAY && t->kind != TK_MAP && t->kind != TK_TUPLE))
    return;
  std::string name = type_name (t);
  if (!composites.emplace (name, t).second)
    return;
  if (t->kind == TK_TUPLE)
    for (VType *e : t->elems)
      collect (e);
  else
    {
      collect (t->elem);
      collect (t->elem2);
    }
}

void
ReflectionWriter::collect_function (FnInfo *f)
{
  resolve_fn (f);
  for (VType *p : f->params)
    collect (p);
  collect (f->ret);
}

/* An entry for the type T with the name NAME of the module MOD.  */

void
ReflectionWriter::type (VType *t, const std::string &name,
			const std::string &mod, const char *kind,
			const std::string &info,
			const std::string *iface_methods)
{
  std::string idx = type_code (t);
  if (idx == "0" || !seen.insert (idx).second)
    return;
  std::string ms = iface_methods ? *iface_methods : methods (t);
  statements.push_back ("add_type_symbol(TypeSymbol{name: " + quoted (name)
			+ ", mod: " + quoted (mod) + ", idx: " + idx
			+ ", language: .v, kind: ." + kind
			+ ", info: TypeInfo(" + info + "), methods: " + ms
			+ "})");
  statements.push_back ("add_type(Type{name: " + quoted (name) + ", idx: "
			+ idx + "})");
}

/* The name NAME of a type without that of its module.  */

std::string
short_name (const std::string &name)
{
  size_t dot = name.find_first_of (".[");
  return dot == std::string::npos || name[dot] != '.' ? name
	 : name.substr (dot + 1);
}

void
ReflectionWriter::write ()
{
  std::vector<Module *> mods (comp.module_order);
  std::sort (mods.begin (), mods.end (), [] (Module *a, Module *b) {
    return a->path < b->path;
  });
  int files = 0;
  for (Module *m : mods)
    {
      statements.push_back ("add_module(" + quoted (m->path) + ")");
      for (FileUnit *fu : m->files)
	{
	  file_index[fu] = ++files;
	  statements.push_back ("add_string(" + quoted (fu->path) + ", "
				+ std::to_string (files) + ")");
	}
    }

  static const struct { const char *name, *kind; } builtins[] = {
    { "void", "void" }, { "voidptr", "voidptr" }, { "byteptr", "byteptr" },
    { "charptr", "charptr" }, { "i8", "i8" }, { "i16", "i16" },
    { "i32", "i32" }, { "int", "int" }, { "i64", "i64" },
    { "isize", "isize" }, { "u8", "u8" }, { "u16", "u16" }, { "u32", "u32" },
    { "u64", "u64" }, { "uint", "uint" }, { "f32", "f32" }, { "f64", "f64" },
    { "char", "char" }, { "bool", "bool" }, { "string", "string" },
    { "rune", "rune" } };
  for (auto &b : builtins)
    if (VType *t = strcmp (b.name, "void") == 0 ? bt.void_
		   : primitive_type (b.name))
      type (t, b.name, "builtin", b.kind, "None{}");

  /* As with the official compiler, the kinds one after another, and the
     types of each by name.  */
  static const struct { TypeKind kind; const char *name; } kinds[] = {
    { TK_STRUCT, "struct" }, { TK_ENUM, "enum" }, { TK_ALIAS, "alias" },
    { TK_SUM, "sum_type" }, { TK_IFACE, "interface" } };
  for (auto &k : kinds)
    for (Module *m : mods)
      for (auto &kv : m->types)
	{
	  VType *t = kv.second;
	  if (!t || t->kind != k.kind || t->is_c || !t->decl || t->mod != m)
	    continue;
	  std::string info, declared;
	  switch (k.kind)
	    {
	    case TK_STRUCT:
	      info = struct_info (t);
	      if (t->st && !t->is_generic_template)
		for (auto &f : t->st->fields)
		  collect (f.type);
	      break;
	    case TK_ENUM:
	      {
		resolve_enum (t);
		std::string vals;
		for (size_t i = 0; i < t->en->names.size (); i++)
		  vals += (i ? ", " : "")
			  + quoted ((t->en->escaped[i] ? "@" : "")
				    + t->en->names[i]);
		info = "Enum{vals: "
		       + (vals.empty () ? "[]string{}" : "[" + vals + "]")
		       + ", is_flag: " + bool_text (t->en->is_flag) + "}";
		break;
	      }
	    case TK_ALIAS:
	      resolve_alias (t);
	      collect (t->elem);
	      info = "Alias{parent_idx: int(" + type_code (t->elem)
		     + "), language: .v}";
	      break;
	    case TK_SUM:
	      {
		std::string vs;
		if (!t->is_generic_template)
		  for (VType *v : sum_variants (t))
		    {
		      collect (v);
		      vs += (vs.empty () ? "VType(" : ", VType(")
			    + type_code (v) + ")";
		    }
		info = "SumType{variants: "
		       + (vs.empty () ? "[]VType{}" : "[" + vs + "]") + "}";
		break;
	      }
	    default:
	      {
		std::vector<std::string> ms;
		if (!t->is_generic_template)
		  resolve_iface (t);
		for (auto &im : t->iface->methods)
		  ms.push_back ("Function{mod_name: " + quoted (m->path)
				+ ", name: " + quoted (im.name) + "}");
		declared = functions (ms);
		info = "Interface{name: " + quoted (short_name (t->name))
		       + ", methods: " + declared + ", is_generic: "
		       + bool_text (t->is_generic_template) + "}";
	      }
	    }
	  type (t, short_name (t->name), m->path, k.name, info,
		k.kind == TK_IFACE ? &declared : nullptr);
	}

  std::vector<std::string> fns;
  for (Module *m : mods)
    {
      for (FnInfo *f : m->all_fns)
	if (f->decl && !f->is_generic && !f->generic_of
	    && !(f->recv && f->recv->is_generic_template))
	  collect_function (f);
      /* In the order of the source.  */
      for (FileUnit *fu : m->files)
	for (Decl *d : fu->decls)
	  if (d->kind == D_FN)
	    {
	      auto it = m->fns.find (d->name);
	      if (it != m->fns.end () && it->second->decl == d
		  && !it->second->is_generic && !it->second->is_c)
		fns.push_back ("add_func(" + function (it->second) + ")");
	    }
    }
  for (auto &kv : composites)
    {
      VType *t = kv.second;
      if (t->kind == TK_ARRAY)
	{
	  int dims = 0;
	  VType *e = t;
	  for (; e && e->kind == TK_ARRAY; e = e->elem)
	    dims++;
	  type (t, kv.first, "", "array", "Array{nr_dims: "
		+ std::to_string (dims) + ", elem_type: int(" + type_code (e)
		+ ")}");
	}
      else if (t->kind == TK_MAP)
	type (t, kv.first, "", "map", "Map{key_type: VType("
	      + type_code (t->elem) + "), value_type: VType("
	      + type_code (t->elem2) + ")}");
      else
	{
	  std::string ts;
	  for (VType *e : t->elems)
	    ts += (ts.empty () ? "VType(" : ", VType(") + type_code (e) + ")";
	  type (t, kv.first, "", "multi_return",
		"MultiReturn{types: [" + ts + "]}");
	}
    }
  statements.insert (statements.end (), fns.begin (), fns.end ());
}

} // anonymous namespace

/* The functions that fill the tables of v.reflection, if the program, whose
   main module is compiled, uses that module.  */

std::vector<tree>
reflection_table_functions ()
{
  std::vector<tree> out;
  Module *r = nullptr;
  for (Module *m : comp.module_order)
    if (m->path == "v.reflection" && !m->files.empty ())
      r = m;
  if (!r)
    return out;
  std::vector<std::string> statements;
  size_t at = 0;
  /* As the official compiler does, many small functions: one of them all
     would take long to compile.  */
  const size_t chunk = 1024;
  do
    {
      tree fndecl = new_function ("__v_reflection_data_"
				  + std::to_string (out.size ()),
				  build_function_type_list (void_type_node,
							    NULL_TREE),
				  false, false);
      /* They run once: small rather than fast.  */
      DECL_ATTRIBUTES (fndecl) = tree_cons (get_identifier ("cold"),
					    NULL_TREE,
					    DECL_ATTRIBUTES (fndecl));
      DECL_UNINLINABLE (fndecl) = 1;
      FnCtx fc;
      fc.in_init = true;
      fc.mod = r;
      fc.file = r->files[0];
      fc.fndecl = fndecl;
      fc.ret = bt.void_;
      current_function_decl = fndecl;
      allocate_struct_function (fndecl, false);
      fc.push_scope ();
      fc.push_stmts ();
      if (out.empty ())
	{
	  ReflectionWriter w (fc);
	  w.write ();
	  statements.swap (w.statements);
	}
      std::string text = "fn () {\n";
      while (at < statements.size () && text.size () < chunk)
	text += statements[at++] + "\n";
      Expr *e = parse_expr_string (text + "}", UNKNOWN_LOCATION);
      if (e && e->kind == E_FN_LIT && e->fn && e->fn->body)
	lower_stmts (fc, e->fn->body->stmts, 0);
      fc.pop_scope ();
      tree body = fc.pop_stmts ();
      finish_function (fndecl, body, fc.vars);
      out.push_back (fndecl);
    }
  while (at < statements.size ());
  return out;
}

} // namespace vfe
