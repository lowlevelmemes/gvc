/* v-ast.cc -- Printing of the V syntax tree.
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
#include "v-ast.h"

namespace vfe {

std::string
typeref_to_string (TypeRef *t)
{
  if (!t)
    return "void";
  switch (t->kind)
    {
    case TR_NAME:
      {
	std::string s = t->mod.empty () ? t->name : t->mod + "." + t->name;
	if (!t->args.empty ())
	  {
	    s += "[";
	    for (size_t i = 0; i < t->args.size (); i++)
	      s += (i ? ", " : "") + typeref_to_string (t->args[i]);
	    s += "]";
	  }
	return s;
      }
    case TR_PTR: return "&" + typeref_to_string (t->elem);
    case TR_ARRAY: return "[]" + typeref_to_string (t->elem);
    case TR_FIXED:
      return "[" + expr_to_string (t->size) + "]" + typeref_to_string (t->elem);
    case TR_MAP:
      return "map[" + typeref_to_string (t->elem) + "]"
	     + typeref_to_string (t->elem2);
    case TR_OPTION:
      return "?" + (t->elem ? typeref_to_string (t->elem) : "");
    case TR_RESULT:
      return "!" + (t->elem ? typeref_to_string (t->elem) : "");
    case TR_CHAN: return "chan " + typeref_to_string (t->elem);
    case TR_THREAD:
      return t->elem ? "thread " + typeref_to_string (t->elem) : "thread";
    case TR_SHARED: return "shared " + typeref_to_string (t->elem);
    case TR_ATOMIC: return "atomic " + typeref_to_string (t->elem);
    case TR_VARIADIC: return "..." + typeref_to_string (t->elem);
    case TR_TYPEOF: return "typeof(" + expr_to_string (t->size) + ")";
    case TR_COMPTIME: return "$comptime(" + expr_to_string (t->size) + ")";
    case TR_TYPE: return "type";
    case TR_TUPLE:
      {
	std::string s = "(";
	for (size_t i = 0; i < t->args.size (); i++)
	  s += (i ? ", " : "") + typeref_to_string (t->args[i]);
	return s + ")";
      }
    case TR_FN:
      {
	std::string s = "fn (";
	for (size_t i = 0; i < t->sig->params.size (); i++)
	  {
	    auto &p = t->sig->params[i];
	    s += (i ? ", " : "");
	    if (p.is_mut)
	      s += "mut ";
	    s += typeref_to_string (p.type);
	  }
	s += ")";
	if (t->sig->ret)
	  s += " " + typeref_to_string (t->sig->ret);
	return s;
      }
    case TR_ANON_STRUCT: return "struct {...}";
    case TR_ANON_UNION: return "union {...}";
    }
  return "?";
}

static const char *
op_text (TokKind k)
{
  return tok_kind_name (k);
}

/* Whether S is the name of a type of the language.  */

bool
is_builtin_type_name (const std::string &s)
{
  static const char *const names[] = {
    "bool", "string", "i8", "i16", "i32", "i64", "i128", "u8", "u16",
    "u32", "u64", "u128", "int", "uint", "rune", "f32", "f64", "voidptr",
    "byteptr", "charptr", "byte", "char", "isize", "usize", "float_literal",
    "int_literal", "thread", "array", "map", "IError", "Error", NULL
  };
  for (int i = 0; names[i]; i++)
    if (s == names[i])
      return true;
  return false;
}

std::string
expr_to_string (Expr *e)
{
  if (!e)
    return "";
  switch (e->kind)
    {
    case E_INT: case E_FLOAT:
      return e->name;
    case E_STRING:
      {
	/* With the quote it was written with.  */
	char q = e->quote ? e->quote : '\'';
	std::string s (1, q);
	for (char c : e->name)
	  {
	    if (c == '\n')
	      s += "\\n";
	    else if (c == '\t')
	      s += "\\t";
	    else if (c == q)
	      s += std::string ("\\") + q;
	    else if (c == '\\')
	      s += "\\\\";
	    else
	      s += c;
	  }
	return (e->str_kind ? std::string (1, e->str_kind) : "") + s + q;
      }
    case E_INTERP:
      {
	std::string q (1, e->quote ? e->quote : '\'');
	std::string s = q;
	for (size_t i = 0; i < e->names.size (); i++)
	  {
	    s += e->names[i];
	    if (i < e->args.size ())
	      {
		s += "${" + expr_to_string (e->args[i]);
		if (i < e->fmts.size () && !e->fmts[i].empty ())
		  s += ":" + e->fmts[i];
		s += "}";
	      }
	  }
	return s + q;
      }
    case E_CHAR:
      return "`" + e->name + "`";
    case E_BOOL:
      return e->flag ? "true" : "false";
    case E_NONE: return "none";
    case E_NIL: return "nil";
    case E_IDENT:
      {
	std::string s = e->name;
	if (!e->targs.empty ())
	  {
	    s += "[";
	    for (size_t i = 0; i < e->targs.size (); i++)
	      s += (i ? ", " : "") + typeref_to_string (e->targs[i]);
	    s += "]";
	  }
	return s;
      }
    case E_AT: return "@" + e->name;
    case E_SELECTOR: return expr_to_string (e->a) + "." + e->name;
    case E_INDEX:
      return expr_to_string (e->a) + (e->flag ? "#[" : "[")
	     + expr_to_string (e->b) + "]";
    case E_RANGE:
      return expr_to_string (e->a) + (e->flag ? "..." : "..")
	     + expr_to_string (e->b);
    case E_CALL:
      {
	std::string s = expr_to_string (e->a) + "(";
	for (size_t i = 0; i < e->args.size (); i++)
	  {
	    s += (i ? ", " : "");
	    if (e->args[i]->is_mut)
	      s += "mut ";
	    s += expr_to_string (e->args[i]);
	  }
	return s + ")";
      }
    case E_PREFIX:
      return std::string (op_text (e->op)) + expr_to_string (e->a);
    case E_POSTFIX:
      return expr_to_string (e->a) + op_text (e->op);
    case E_INFIX:
      return expr_to_string (e->a) + " " + op_text (e->op) + " "
	     + expr_to_string (e->b);
    case E_IS:
      return expr_to_string (e->a) + (e->flag ? " !is " : " is ")
	     + typeref_to_string (e->type)
	     + (e->name.empty () ? "" : "." + e->name);
    case E_AS:
      return expr_to_string (e->a) + " as " + typeref_to_string (e->type);
    case E_STRUCT_INIT:
      {
	std::string s = (e->type ? typeref_to_string (e->type) : "") + "{";
	for (size_t i = 0; i < e->args.size (); i++)
	  {
	    s += (i ? ", " : "");
	    if (i < e->names.size ())
	      s += e->names[i] + ": ";
	    s += expr_to_string (e->args[i]);
	  }
	return s + "}";
      }
    case E_ARRAY_LIT:
      {
	std::string s = "[";
	for (size_t i = 0; i < e->args.size (); i++)
	  s += (i ? ", " : "") + expr_to_string (e->args[i]);
	return s + "]" + (e->flag ? "!" : "");
      }
    case E_ARRAY_INIT:
    case E_CHAN_INIT:
      return typeref_to_string (e->type) + "{...}";
    case E_MAP_LIT:
      return "{...}";
    case E_IF: return "if ...";
    case E_MATCH: return "match " + expr_to_string (e->a) + " {...}";
    case E_SELECT: return "select {...}";
    case E_OR:
      if (e->or_kind == OR_PROPAGATE_OPT)
	return expr_to_string (e->a) + "?";
      if (e->or_kind == OR_PROPAGATE_RES)
	return expr_to_string (e->a) + "!";
      return expr_to_string (e->a) + " or {...}";
    case E_FN_LIT: return "fn (...) {...}";
    case E_LAMBDA: return "|...| " + expr_to_string (e->a);
    case E_UNSAFE: return "unsafe {...}";
    case E_TYPEOF:
      return "typeof(" + (e->type ? typeref_to_string (e->type)
				  : expr_to_string (e->a)) + ")";
    case E_SIZEOF:
      return "sizeof(" + (e->type ? typeref_to_string (e->type)
				  : expr_to_string (e->a)) + ")";
    case E_OFFSETOF:
      return "__offsetof(" + typeref_to_string (e->type) + ", " + e->name
	     + ")";
    case E_ISREFTYPE: return "isreftype(...)";
    case E_DUMP: return "dump(" + expr_to_string (e->a) + ")";
    case E_SPAWN: return "spawn " + expr_to_string (e->a);
    case E_ENUM_VAL: return "." + e->name;
    case E_PAREN: return "(" + expr_to_string (e->a) + ")";
    case E_TYPE: return typeref_to_string (e->type);
    case E_SPREAD: return "..." + expr_to_string (e->a);
    case E_LOCK: return "lock {...}";
    case E_COMPTIME_CALL: return "$" + e->name + "(...)";
    case E_COMPTIME_SELECTOR:
      return expr_to_string (e->a) + ".$" + (e->b ? "(" + expr_to_string
					     (e->b) + ")" : e->name);
    case E_LIKELY: return "_likely_(" + expr_to_string (e->a) + ")";
    case E_TUPLE:
      {
	std::string s;
	for (size_t i = 0; i < e->args.size (); i++)
	  s += (i ? ", " : "") + expr_to_string (e->args[i]);
	return s;
      }
    }
  return "?";
}

static void
indent (FILE *out, int n)
{
  for (int i = 0; i < n; i++)
    fputs ("  ", out);
}

static void dump_block (Block *b, FILE *out, int ind);

static void
dump_stmt (Stmt *s, FILE *out, int ind)
{
  indent (out, ind);
  switch (s->kind)
    {
    case S_EXPR:
      fprintf (out, "%s\n", expr_to_string (s->expr).c_str ());
      break;
    case S_DECL:
    case S_ASSIGN:
      for (size_t i = 0; i < s->lhs.size (); i++)
	fprintf (out, "%s%s%s", i ? ", " : "",
		 s->kind == S_DECL && s->lhs_mut[i] ? "mut " : "",
		 expr_to_string (s->lhs[i]).c_str ());
      fprintf (out, " %s ", tok_kind_name (s->op));
      for (size_t i = 0; i < s->rhs.size (); i++)
	fprintf (out, "%s%s", i ? ", " : "", expr_to_string (s->rhs[i]).c_str ());
      fprintf (out, "\n");
      break;
    case S_RETURN:
      fprintf (out, "return");
      for (size_t i = 0; i < s->rhs.size (); i++)
	fprintf (out, "%s %s", i ? "," : "", expr_to_string (s->rhs[i]).c_str ());
      fprintf (out, "\n");
      break;
    case S_BREAK: fprintf (out, "break %s\n", s->label.c_str ()); break;
    case S_CONTINUE: fprintf (out, "continue %s\n", s->label.c_str ()); break;
    case S_FOR_IN:
      fprintf (out, "for %s, %s in %s\n", s->key_var.c_str (),
	       s->val_var.c_str (), expr_to_string (s->expr).c_str ());
      dump_block (s->body, out, ind + 1);
      break;
    case S_FOR_C:
      fprintf (out, "for (c) %s\n", expr_to_string (s->expr).c_str ());
      dump_block (s->body, out, ind + 1);
      break;
    case S_FOR_COND:
      fprintf (out, "for %s\n", expr_to_string (s->expr).c_str ());
      dump_block (s->body, out, ind + 1);
      break;
    case S_FOR:
      fprintf (out, "for\n");
      dump_block (s->body, out, ind + 1);
      break;
    case S_BLOCK:
      fprintf (out, "%s{\n", s->is_unsafe ? "unsafe " : "");
      dump_block (s->body, out, ind + 1);
      break;
    case S_DEFER:
      fprintf (out, "defer\n");
      dump_block (s->body, out, ind + 1);
      break;
    case S_ASSERT:
      fprintf (out, "assert %s\n", expr_to_string (s->expr).c_str ());
      break;
    case S_GOTO: fprintf (out, "goto %s\n", s->label.c_str ()); break;
    case S_LABEL: fprintf (out, "%s:\n", s->label.c_str ()); break;
    case S_COMPTIME_IF:
      fprintf (out, "$if %s\n", expr_to_string (s->expr).c_str ());
      dump_block (s->body, out, ind + 1);
      break;
    case S_COMPTIME_FOR:
      fprintf (out, "$for %s in %s\n", s->val_var.c_str (),
	       expr_to_string (s->expr).c_str ());
      dump_block (s->body, out, ind + 1);
      break;
    default:
      fprintf (out, "<stmt %d>\n", (int) s->kind);
    }
}

static void
dump_block (Block *b, FILE *out, int ind)
{
  if (!b)
    return;
  for (auto *s : b->stmts)
    dump_stmt (s, out, ind);
}

void
dump_file_unit (FileUnit *fu, FILE *out)
{
  fprintf (out, "file %s module %s\n", fu->path.c_str (),
	   fu->module_name.c_str ());
  for (auto &imp : fu->imports)
    fprintf (out, "  import %s as %s\n", imp.path.c_str (),
	     imp.alias.c_str ());
  for (auto *d : fu->decls)
    {
      switch (d->kind)
	{
	case D_FN:
	  {
	    FnDecl *f = static_cast<FnDecl *> (d);
	    fprintf (out, "  fn %s%s%s(", f->is_method
		     ? ("(" + typeref_to_string (f->receiver.type) + ") ").c_str ()
		     : "", f->static_type.empty () ? ""
		     : (f->static_type + ".").c_str (), f->name.c_str ());
	    for (size_t i = 0; i < f->sig.params.size (); i++)
	      fprintf (out, "%s%s %s", i ? ", " : "",
		       f->sig.params[i].name.c_str (),
		       typeref_to_string (f->sig.params[i].type).c_str ());
	    fprintf (out, ") %s\n", typeref_to_string (f->sig.ret).c_str ());
	    dump_block (f->body, out, 2);
	    break;
	  }
	case D_STRUCT:
	  {
	    StructDecl *s = static_cast<StructDecl *> (d);
	    fprintf (out, "  struct %s\n", s->name.c_str ());
	    for (auto &f : s->fields)
	      fprintf (out, "    %s %s%s\n", f.name.c_str (),
		       typeref_to_string (f.type).c_str (),
		       f.def ? (" = " + expr_to_string (f.def)).c_str () : "");
	    break;
	  }
	case D_ENUM:
	  fprintf (out, "  enum %s\n", d->name.c_str ());
	  break;
	case D_TYPE:
	  fprintf (out, "  type %s\n", d->name.c_str ());
	  break;
	case D_INTERFACE:
	  fprintf (out, "  interface %s\n", d->name.c_str ());
	  break;
	case D_CONST:
	  fprintf (out, "  const %s = %s\n", d->name.c_str (),
		   expr_to_string (static_cast<ConstDecl *> (d)->value).c_str ());
	  break;
	case D_GLOBAL:
	  fprintf (out, "  __global %s\n", d->name.c_str ());
	  break;
	}
    }
  for (auto *s : fu->script)
    dump_stmt (s, out, 1);
}

} // namespace vfe
