/* v-ast.h -- Abstract syntax tree of the V front end.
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

#ifndef GCC_V_AST_H
#define GCC_V_AST_H

#include "v-lex.h"

namespace vfe {

struct Expr;
struct Stmt;
struct Block;
struct FnDecl;
struct StructDecl;
struct Module;
struct FileUnit;

/* An argument of a call-style attribute, `@[Route('/x', count: 3)]`.  */
struct AttrArg
{
  std::string key;		/* Empty for a positional argument.  */
  /* 's' string, 'i' integer, 'b' bool, 'e' enum value (`.name`), 'r'
     anything else, as its text.  */
  char kind = 'r';
  std::string text;
  /* The quote of a string, and whether it is raw (`r'...'`).  */
  char quote = 0;
  bool raw = false;
  location_t loc = UNKNOWN_LOCATION;
};

/* An attribute: @[name], @[name: arg], @[if cond ?].  */
struct Attr
{
  std::string name;
  std::string arg;
  /* The arguments of a call-style attribute, in order.  */
  std::vector<AttrArg> args;
  bool call_style = false;
  /* The file that declares it, whose module names its schema.  */
  FileUnit *file = nullptr;
  bool has_arg = false;
  bool arg_is_string = false;
  bool name_is_string = false;	/* @['name'] */
  /* The quote of the string of the name or of the argument, and whether
     it is raw (`r'...'`).  */
  char quote = 0;
  bool raw = false;
  /* The named arguments of a call-style attribute: name(key: value).  */
  std::map<std::string, std::string> named;
  Expr *cond = nullptr;		/* For @[if cond].  */
  location_t loc = UNKNOWN_LOCATION;
};

typedef std::vector<Attr> Attrs;

/* The arguments of the attribute A for a schema: those of a call-style
   attribute, or the argument of `@[name: arg]` as the one positional
   argument.  */

inline std::vector<AttrArg>
attr_args (const Attr &a)
{
  if (a.call_style || !a.has_arg)
    return a.args;
  AttrArg x;
  x.text = a.arg;
  x.loc = a.loc;
  const std::string &t = a.arg;
  bool num = !t.empty ();
  for (size_t i = 0; i < t.size (); i++)
    if (!((t[i] >= '0' && t[i] <= '9') || t[i] == '_'
	  || (i == 0 && t[i] == '-' && t.size () > 1)
	  || (i == 1 && t[0] == '0'
	      && (t[i] == 'x' || t[i] == 'o' || t[i] == 'b'))
	  || (t.size () > 2 && t[1] == 'x'
	      && ((t[i] >= 'a' && t[i] <= 'f') || (t[i] >= 'A' && t[i] <= 'F')))))
      num = false;
  x.kind = a.arg_is_string ? 's'
	   : (t == "true" || t == "false") ? 'b'
	   : num ? 'i'
	   : (t.size () > 1 && t[0] == '.') ? 'e' : 'r';
  if (x.kind == 'e')
    x.text = t.substr (1);
  return std::vector<AttrArg> (1, x);
}

const Attr *find_attr (const Attrs &attrs, const char *name);

/* Syntactic type expressions.  */
enum TypeRefKind
{
  TR_NAME,		/* name, mod.name, C.name, with optional generic args.  */
  TR_PTR,		/* &elem */
  TR_ARRAY,		/* []elem */
  TR_FIXED,		/* [size]elem */
  TR_MAP,		/* map[elem]elem2 */
  TR_OPTION,		/* ?elem (elem may be null: ?void) */
  TR_RESULT,		/* !elem (elem may be null: !void) */
  TR_FN,		/* fn (...) ret */
  TR_CHAN,		/* chan elem */
  TR_THREAD,		/* thread elem (elem may be null) */
  TR_SHARED,		/* shared elem */
  TR_ATOMIC,		/* atomic elem */
  TR_TUPLE,		/* (a, b, ...) in return position */
  TR_ANON_STRUCT,	/* struct { ... } */
  TR_ANON_UNION,	/* union { ... } */
  TR_VARIADIC,		/* ...elem (parameters only) */
  TR_TYPEOF,		/* typeof(size): the type of the expression SIZE */
  TR_COMPTIME,		/* $comptime(size): the type that SIZE returns */
  TR_TYPE		/* type: the result of a function that returns one */
};

struct FnSig;

struct TypeRef
{
  TypeRefKind kind;
  location_t loc = UNKNOWN_LOCATION;
  std::string mod;		/* Module qualifier, or "C".  */
  std::string name;
  std::vector<TypeRef *> args;	/* Generic arguments or tuple members.  */
  TypeRef *elem = nullptr;
  TypeRef *elem2 = nullptr;
  Expr *size = nullptr;
  FnSig *sig = nullptr;
  StructDecl *anon = nullptr;
  Attrs attrs;			/* @[callconv] etc. on fn types.  */
};

struct Param
{
  std::string name;
  TypeRef *type = nullptr;
  bool is_mut = false;
  bool is_shared = false;
  bool is_variadic = false;
  location_t loc = UNKNOWN_LOCATION;
};

struct FnSig
{
  std::vector<Param> params;
  TypeRef *ret = nullptr;	/* Null for no return value.  */
  bool c_variadic = false;	/* ...voidptr in C declarations.  */
};

/* Expressions.  */
enum ExprKind
{
  E_INT, E_FLOAT, E_STRING, E_INTERP, E_CHAR, E_BOOL, E_NONE, E_NIL,
  E_IDENT,		/* name (generic args in targs) */
  E_AT,			/* @FN ... */
  E_SELECTOR,		/* a.name */
  E_INDEX,		/* a[b], gated: a#[b] */
  E_RANGE,		/* a..b, a...b */
  E_CALL,		/* a(args) */
  E_PREFIX,		/* op a */
  E_INFIX,		/* a op b */
  E_POSTFIX,		/* a++ a-- */
  E_IS,			/* a is T / a !is T */
  E_AS,			/* a as T */
  E_STRUCT_INIT,	/* T{...} */
  E_ARRAY_LIT,		/* [a, b, c] / [a, b]! */
  E_ARRAY_INIT,		/* []T{len: cap: init:} / [N]T{} */
  E_MAP_LIT,		/* {k: v} / map[K]V{} */
  E_CHAN_INIT,		/* chan T{cap: n} */
  E_IF,			/* if / if guard / $if */
  E_MATCH,
  E_SELECT,
  E_OR,			/* a or {...}, a?, a! */
  E_FN_LIT,		/* anonymous function / closure */
  E_LAMBDA,		/* |x, y| expr */
  E_UNSAFE,		/* unsafe { ... } */
  E_TYPEOF,
  E_SIZEOF,
  E_OFFSETOF,
  E_ISREFTYPE,
  E_DUMP,
  E_SPAWN,		/* spawn call / go call */
  E_ENUM_VAL,		/* .name */
  E_PAREN,
  E_TYPE,		/* A type in expression position.  */
  E_SPREAD,		/* ...a */
  E_LOCK,		/* lock/rlock as an expression */
  E_COMPTIME_CALL,	/* $name(args) */
  E_COMPTIME_SELECTOR,	/* a.$(b) / a.$method */
  E_LIKELY,		/* _likely_(a) / _unlikely_(a) */
  E_TUPLE		/* a, b (in return/assign rhs) */
};

enum OrKind
{
  OR_BLOCK,		/* or { ... } */
  OR_PROPAGATE_OPT,	/* ? */
  OR_PROPAGATE_RES	/* ! */
};

struct IfBranch
{
  Expr *cond = nullptr;		/* Null for the else branch.  */
  /* If guards: `if a, mut b := expr {`.  */
  bool is_guard = false;
  std::vector<std::string> guard_vars;
  std::vector<bool> guard_mut;
  std::vector<location_t> guard_locs;
  Block *body = nullptr;
  location_t loc = UNKNOWN_LOCATION;
};

struct MatchBranch
{
  std::vector<Expr *> patterns;	/* Empty for else.  */
  bool is_else = false;
  Block *body = nullptr;
  location_t loc = UNKNOWN_LOCATION;
  /* Named sum variant payload bindings: Expr.Count(n).  */
  std::string bind_name;
};

struct SelectBranch
{
  /* One of: `x := <-ch`, `x = <-ch`, `<-ch`, `ch <- v`, a timeout
     expression, or else.  */
  Stmt *stmt = nullptr;
  Expr *timeout = nullptr;
  bool is_else = false;
  Block *body = nullptr;
  location_t loc = UNKNOWN_LOCATION;
};

struct Expr
{
  ExprKind kind;
  location_t loc = UNKNOWN_LOCATION;
  TokKind op = T_EOF;
  std::string name;		/* Identifiers, literal text, selector names.  */
  std::string mod;		/* Qualifier for idents (resolved later).  */
  char str_kind = 0;
  char quote = 0;		/* The quote of a string literal.  */
  bool flag = false;		/* Kind-specific: gated index, inclusive
				   range, fixed array literal, is_go, ...  */
  bool is_mut = false;		/* `mut` argument / `if mut x is`.  */
  bool is_shared = false;	/* `shared` argument.  */
  bool is_atomic = false;	/* `atomic x := ...`.  */
  Expr *a = nullptr;
  Expr *b = nullptr;
  Expr *c = nullptr;
  std::vector<Expr *> args;
  std::vector<std::string> names;	/* Field names, lambda params.  */
  std::vector<bool> names_mut;		/* `mut` lambda params.  */
  std::vector<std::string> fmts;	/* Interpolation formats.  */
  std::vector<TypeRef *> targs;		/* Generic type arguments.  */
  TypeRef *type = nullptr;
  Block *block = nullptr;
  OrKind or_kind = OR_BLOCK;
  std::vector<IfBranch> ifs;
  std::vector<MatchBranch> matches;
  std::vector<SelectBranch> selects;
  FnDecl *fn = nullptr;		/* E_FN_LIT.  */
  bool is_comptime = false;	/* $if.  */
  /* For struct init: positional fields; update base in c.  */
  bool positional = false;
  /* Of a spawn: nothing keeps the handle of the thread.  */
  bool discarded = false;
  /* Lock expression: lock names / rlock names.  */
  std::vector<Expr *> rargs;
};

/* Statements.  */
enum StmtKind
{
  S_EXPR, S_DECL, S_ASSIGN, S_RETURN, S_BREAK, S_CONTINUE,
  S_FOR_C, S_FOR_IN, S_FOR_COND, S_FOR, S_BLOCK, S_DEFER, S_ASSERT,
  S_LOCK, S_GOTO, S_LABEL, S_COMPTIME_IF, S_COMPTIME_FOR, S_ASM,
  S_HASH, S_STRUCT, S_EMPTY
};

struct Stmt
{
  StmtKind kind;
  location_t loc = UNKNOWN_LOCATION;
  TokKind op = T_EOF;		/* Assignment operator.  */
  std::vector<Expr *> lhs;
  std::vector<Expr *> rhs;
  std::vector<bool> lhs_mut;	/* For declarations.  */
  bool is_static = false;	/* mut static x := ...  */
  bool is_volatile = false;	/* mut volatile x := ...  */
  Expr *expr = nullptr;		/* S_EXPR, conditions, assert, ...  */
  Expr *msg = nullptr;		/* Assert message.  */
  Stmt *init = nullptr;		/* C for.  */
  Stmt *post = nullptr;
  std::string label;
  std::string key_var, val_var;	/* for k, v in ...  */
  location_t key_loc = UNKNOWN_LOCATION, val_loc = UNKNOWN_LOCATION;
  bool val_mut = false;
  bool key_mut = false;
  Block *body = nullptr;
  bool fn_scope = false;	/* defer(fn) */
  bool is_unsafe = false;	/* unsafe { } block.  */
  /* $if: the condition is in expr, else in else_stmt.  */
  Stmt *else_stmt = nullptr;
  std::string text;		/* asm / # text.  */
  std::vector<std::string> asm_lines;
  std::string asm_arch;
  StructDecl *sdecl = nullptr;	/* S_STRUCT: a struct of the function.  */
};

struct Block
{
  std::vector<Stmt *> stmts;
  location_t loc = UNKNOWN_LOCATION;
  location_t end_loc = UNKNOWN_LOCATION;
};

/* Declarations.  */

enum DeclKind
{
  D_FN, D_STRUCT, D_ENUM, D_TYPE, D_INTERFACE, D_CONST, D_GLOBAL
};

struct Decl
{
  DeclKind kind;
  std::string name;
  location_t loc = UNKNOWN_LOCATION;
  bool is_pub = false;
  Attrs attrs;
  Module *mod = nullptr;
  FileUnit *file = nullptr;
  Decl (DeclKind k) : kind (k) {}
  virtual ~Decl () {}
};

struct Capture
{
  std::string name;
  bool is_mut = false;
  bool is_shared = false;	/* `shared x`: the shared object itself.  */
  bool is_atomic = false;	/* `atomic x`: an atomic copy per call.  */
  location_t loc = UNKNOWN_LOCATION;
};

struct FnDecl : Decl
{
  FnDecl () : Decl (D_FN) {}
  bool is_method = false;
  Param receiver;
  std::string static_type;		/* fn Type.name () */
  std::vector<TypeRef *> static_type_args;
  bool is_c = false;			/* fn C.name */
  bool is_operator = false;
  std::vector<std::string> generic_params;
  std::vector<TypeRef *> generic_constraints;
  FnSig sig;
  Block *body = nullptr;
  std::vector<Capture> captures;
  bool is_anon = false;
  bool is_interface_method = false;
  bool iface_mut = false;		/* Method in an interface mut: section.  */
};

struct FieldDecl
{
  std::string name;
  TypeRef *type = nullptr;
  Expr *def = nullptr;
  bool is_pub = false;
  bool is_mut = false;
  bool is_global = false;
  bool is_embed = false;
  bool is_volatile = false;
  Attrs attrs;
  location_t loc = UNKNOWN_LOCATION;
};

struct StructDecl : Decl
{
  StructDecl () : Decl (D_STRUCT) {}
  bool is_union = false;
  bool is_c = false;
  std::vector<std::string> generic_params;
  std::vector<FieldDecl> fields;
  std::vector<TypeRef *> implements;
};

struct EnumField
{
  std::string name;
  bool escaped = false;		/* Declared as `@name`.  */
  Expr *value = nullptr;
  Attrs attrs;
  location_t loc = UNKNOWN_LOCATION;
};

struct EnumDecl : Decl
{
  EnumDecl () : Decl (D_ENUM) {}
  TypeRef *base = nullptr;
  std::vector<EnumField> fields;
};

struct TypeDecl : Decl
{
  TypeDecl () : Decl (D_TYPE) {}
  std::vector<std::string> generic_params;
  bool is_c = false;
  /* A plain alias has one variant and no variant names.  */
  std::vector<TypeRef *> variants;
  /* Named sum variants: Name(Type) / Name.  Empty when unnamed.  */
  std::vector<std::string> variant_names;
  bool is_sum = false;
};

struct InterfaceDecl : Decl
{
  InterfaceDecl () : Decl (D_INTERFACE) {}
  std::vector<std::string> generic_params;
  std::vector<FieldDecl> fields;
  std::vector<FnDecl *> methods;
  std::vector<TypeRef *> embeds;
};

struct ConstDecl : Decl
{
  ConstDecl () : Decl (D_CONST) {}
  Expr *value = nullptr;
};

struct GlobalDecl : Decl
{
  GlobalDecl () : Decl (D_GLOBAL) {}
  TypeRef *type = nullptr;
  Expr *value = nullptr;
  bool is_const = false;
  bool is_volatile = false;
};

struct ImportDecl
{
  std::string path;		/* a.b.c */
  std::string alias;		/* Defaults to the last path component.  */
  std::vector<std::string> symbols;
  location_t loc = UNKNOWN_LOCATION;
  /* The import of os that a .vsh script has, whose public functions and
     constants it uses without the module's name.  */
  bool all_symbols = false;
};

struct FileUnit
{
  std::string path;
  std::string module_name;
  location_t module_loc = UNKNOWN_LOCATION;
  Attrs module_attrs;
  std::vector<ImportDecl> imports;
  std::vector<Decl *> decls;
  std::vector<Stmt *> script;	/* Top-level statements.  */
  /* Module-scope $comptime(...) statements.  */
  std::vector<Stmt *> comptime_stmts;
  Module *mod = nullptr;
  bool is_translated = false;
};

/* Interface used by the parser to decide top-level $if blocks.  */
typedef bool (*static_cond_fn) (Expr *cond);

/* Parse the tokens of a file.  SIBLINGS and IMPORTED are the type names that
   do not start with a capital letter of the other files of the module, and
   of the modules that the file imports.  */
FileUnit *parse_file (const char *path, std::vector<Token> &toks,
		      const std::set<std::string> &siblings,
		      const std::set<std::string> &imported,
		      static_cond_fn eval_cond);

/* Parse a standalone expression from TEXT (used for format specs).  */
Expr *parse_expr_string (const std::string &text, location_t loc);

/* Debug dump.  */
void dump_file_unit (FileUnit *fu, FILE *out);
std::string expr_to_string (Expr *e);
bool is_builtin_type_name (const std::string &s);
std::string typeref_to_string (TypeRef *t);

/* Helpers to build nodes.  */
Expr *new_expr (ExprKind k, location_t loc);
Stmt *new_stmt (StmtKind k, location_t loc);
TypeRef *new_typeref (TypeRefKind k, location_t loc);

} // namespace vfe

#endif /* GCC_V_AST_H */
