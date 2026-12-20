/* v-frontend.h -- Shared declarations of the V front end.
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

#ifndef GCC_V_FRONTEND_H
#define GCC_V_FRONTEND_H

#include "v-ast.h"

namespace vfe {

/* Command line options.  */
struct Options
{
  std::vector<std::string> import_paths;
  std::map<std::string, std::string> defines;
  const char *iprefix = nullptr;
  const char *imultilib = nullptr;
  bool nostdinc = false;
  bool freestanding = false;
};

extern Options opts;

void add_global_decl (tree decl);
tree translation_unit_decl ();
void init_types ();
void compile_files (unsigned n, const char **names);

/* ---------------------------------------------------------------------
   Semantic types.  */

enum TypeKind
{
  TK_ERROR,	/* Poison; suppresses further diagnostics.  */
  TK_VOID,
  TK_BOOL,
  TK_INT,	/* All integer types, including rune and char.  */
  TK_FLOAT,
  TK_INT_LIT,	/* Untyped integer literal.  */
  TK_FLOAT_LIT,	/* Untyped float literal.  */
  TK_STRING,
  TK_VOIDPTR,
  TK_NIL,	/* The type of `nil`.  */
  TK_NONE,	/* The type of `none`.  */
  TK_PTR,
  TK_ARRAY,
  TK_FIXED,
  TK_MAP,
  TK_STRUCT,	/* Also unions and C structs.  */
  TK_ENUM,
  TK_ALIAS,
  TK_SUM,
  TK_IFACE,
  TK_OPTION,
  TK_RESULT,
  TK_FN,
  TK_TUPLE,
  TK_CHAN,
  TK_THREAD,
  TK_SHARED,
  TK_GENERIC	/* An unsubstituted type parameter.  */
};

struct VType;
struct FnInfo;
struct Module;

struct FieldInfo
{
  std::string name;
  VType *type = nullptr;
  Expr *def = nullptr;
  bool is_pub = false;
  bool is_mut = false;
  bool is_global = false;	/* In a __global: section.  */
  bool is_embed = false;
  bool is_volatile = false;
  bool is_atomic = false;	/* `name atomic T`.  */
  bool is_c_ptr = false;	/* Declared as a charptr or a byteptr.  */
  const Attrs *attrs = nullptr;
  tree field = NULL_TREE;
  location_t loc = UNKNOWN_LOCATION;
};

struct StructInfo
{
  std::vector<FieldInfo> fields;
  bool is_union = false;
  bool resolved = false;
  bool resolving = false;
  bool is_params = false;
  bool is_heap = false;
  bool is_noinit = false;
  bool is_packed = false;
  /* For generic instances: the generic arguments by parameter name.  */
  std::map<std::string, VType *> subst;
  /* For the structs of functions: the types of the function.  */
  std::map<std::string, VType *> locals;
};

struct EnumInfo
{
  std::vector<std::string> names;
  std::vector<bool> escaped;	/* Which are declared as `@name`.  */
  std::vector<long long> values;
  /* In a helper program of compile-time evaluation, which values are not
     known yet.  */
  std::vector<bool> unknown;
  std::vector<const Attrs *> attrs;
  VType *base = nullptr;
  bool is_flag = false;
  bool resolved = false;
};

struct IfaceMethod
{
  std::string name;
  std::vector<VType *> params;	/* Excluding the receiver.  */
  std::vector<bool> param_mut;
  VType *ret = nullptr;
  bool is_mut = false;
  bool variadic = false;
  bool is_unsafe = false;	/* @[unsafe].  */
};

struct IfaceInfo
{
  std::vector<FieldInfo> fields;
  std::vector<IfaceMethod> methods;
  std::vector<VType *> embeds;		/* The embedded interfaces.  */
  bool resolved = false;
  bool resolving = false;
  /* Interface methods with bodies: fn (i Iface) name () {...}.  */
};

struct VType
{
  TypeKind kind;
  std::string name;	/* V spelling, used in messages and printing.  */
  std::string cname;	/* Symbol-safe spelling, not unique.  */
  /* For the anonymous structs and those of functions: what tells them from
     others of their module.  */
  std::string ident;
  VType *elem = nullptr;	/* ptr/array/fixed/map key/option/... */
  VType *elem2 = nullptr;	/* map value.  */
  long long len = 0;		/* Fixed array length.  */
  int bits = 0;			/* Integer/float width.  */
  bool is_signed = false;
  bool is_rune = false;
  bool is_char = false;
  /* Function types.  */
  std::vector<VType *> params;
  std::vector<bool> param_mut;
  VType *ret = nullptr;
  bool variadic = false;	/* Last parameter is ...T (an array).  */
  bool c_variadic = false;
  /* The type argument `atomic fn (...) ...', an alias of the function type
     that conditions on types tell from it.  */
  bool atomic_arg = false;
  /* The names of the parameters of the first function literal that has
     the type.  */
  std::vector<std::string> param_names;
  /* Tuples, sum variants, generic arguments.  */
  std::vector<VType *> elems;
  std::vector<std::string> variant_names;
  StructInfo *st = nullptr;
  EnumInfo *en = nullptr;
  IfaceInfo *iface = nullptr;
  Decl *decl = nullptr;
  Module *mod = nullptr;
  bool is_c = false;
  /* An anonymous struct or union in the declaration of a C struct.  */
  bool in_c_struct = false;
  bool is_generic_template = false;
  VType *generic_of = nullptr;	/* Template of a generic instance.  */
  std::vector<std::string> generic_params;
  std::map<std::string, FnInfo *> methods;
  tree gtype = NULL_TREE;
  tree typeinfo = NULL_TREE;	/* VAR_DECL of the type descriptor.  */
  tree str_fn = NULL_TREE;
  tree eq_fn = NULL_TREE;
  bool laying_out = false;
  /* GTYPE is a struct's record that a pointer to it was made for before
     the struct was laid out, which it will be.  */
  bool shell = false;
};

/* Integer and float type singletons.  */
struct BuiltinTypes
{
  VType *err, *void_, *bool_, *i8, *i16, *i32, *i64, *i128, *u8, *u16, *u32,
    *u64, *u128, *int_, *uint, *isize, *rune, *char_, *f32, *f64, *int_lit,
    *float_lit, *string, *voidptr, *nil, *none, *byteptr, *charptr;
  /* Builtin named types from the builtin module.  */
  VType *ierror = nullptr;
  VType *array_flags = nullptr;	/* builtin.ArrayFlags.  */
  VType *error_struct = nullptr;
  VType *array_struct = nullptr;
  VType *thread_any = nullptr;
};

extern BuiltinTypes bt;

VType *ptr_to (VType *t);

/* Whether NAME is a builtin type that the official compiler does not let
   name a variable, a parameter or a constant, or with GLOBAL, a
   global.  */
bool reserved_type_name (const std::string &name, bool global = false);
VType *array_of (VType *t);
VType *fixed_of (VType *t, long long len);
VType *map_of (VType *k, VType *v);
VType *option_of (VType *t);
VType *result_of (VType *t);
VType *chan_of (VType *t);
VType *thread_of (VType *t);
VType *shared_of (VType *t);
VType *tuple_of (const std::vector<VType *> &elems);
VType *fn_type (const std::vector<VType *> &params,
		const std::vector<bool> &muts, VType *ret, bool variadic,
		bool c_variadic);
VType *generic_param_type (const std::string &name);

/* Strip aliases.  */
VType *unalias (VType *t);
bool is_integer (VType *t);
bool is_float (VType *t);
bool is_numeric (VType *t);
bool is_pointer (VType *t);
bool is_ptr_like (VType *t);
bool type_has_generic (VType *t);
std::string type_name (VType *t);

/* A text that tells T from all other types, the same in each module.  */
std::string type_identity (VType *t);
/* The hash of the TEXT that tells something from others, as the end of its
   symbol.  */
std::string symbol_hash (const std::string &text);
/* The name of T in the symbols that are gvc's own, for T only.  */
std::string type_symbol (VType *t);
/* Whether the names of module M, or of T in the names of generic instances,
   cannot be read otherwise, and whether NAME has only one `_' at a time,
   between small letters and digits.  */
bool plain_module_p (Module *m);
bool plain_type_p (VType *t);
bool plain_name_p (const std::string &name);

/* Build the GCC type for T.  */
tree gcc_type (VType *t);
/* Mark DECL, of type T, as declared volatile.  */
void mark_volatile_decl (tree decl, VType *t);
/* Atomic variables and fields.  */
bool atomic_type_ok (VType *t);
void mark_atomic_decl (tree decl, bool heap);
/* The layout of a struct type, completing it if needed.  */
void complete_struct (VType *t);
bool unknown_c_layout (VType *t, location_t loc);
tree field_decl (VType *t, const std::string &name);
tree gcc_string_type ();
tree gcc_array_type ();
tree gcc_iface_type ();
tree gcc_mut_opt_type ();
tree option_state_field (tree opt_type);
tree option_value_field (tree opt_type);
tree result_err_field (tree res_type);

/* ---------------------------------------------------------------------
   Declarations.  */

struct ConstInfo
{
  /* The type of one whose value takes the address of a part of it.  */
  VType *own_type = nullptr;
  ConstDecl *decl = nullptr;
  Module *mod = nullptr;
  VType *type = nullptr;
  tree var = NULL_TREE;		/* Global variable, if not folded.  */
  tree folded = NULL_TREE;	/* Constant value, if foldable.  */
  bool resolving = false;
  bool resolved = false;
  bool needs_init = false;
  /* Not folded, but initialized statically rather than at run time.  */
  bool is_static = false;
  bool used = false;		/* Referenced by the code (see v-ctfe.cc).  */
};

struct GlobalInfo
{
  GlobalDecl *decl = nullptr;
  Module *mod = nullptr;
  VType *type = nullptr;
  tree var = NULL_TREE;
  bool resolved = false;
  bool resolving = false;
  bool is_c_extern = false;
  bool is_shared = false;
  /* Whether the initial value is set at run time, by the initialization
     of the module: -1 until it is known.  */
  int run_time_init = -1;
};

struct FnInfo
{
  FnDecl *decl = nullptr;
  Module *mod = nullptr;
  std::string name;		/* V name (method name for methods).  */
  std::string symbol;		/* Assembler name.  */
  VType *recv = nullptr;	/* Receiver type (after stripping &).  */
  bool recv_ptr = false;	/* Receiver passed as a pointer.  */
  bool recv_mut = false;
  /* The receiver is a structured generic pattern: Expect[[]T].  */
  bool structured_recv = false;
  /* The other methods of the same name on the same generic type, for
     other receiver patterns and concrete receivers (Expect[[]int]).  */
  std::vector<FnInfo *> recv_alts;
  bool recv_shared = false;
  std::vector<std::string> param_names;
  std::vector<VType *> params;
  std::vector<bool> param_mut;	/* Passed by reference.  */
  VType *ret = nullptr;
  bool variadic = false;
  bool c_variadic = false;
  bool is_c = false;
  bool is_generic = false;
  bool resolved = false;
  bool resolving = false;
  bool is_builtin_intrinsic = false;
  bool noreturn = false;
  bool is_static_method = false;
  /* A method's symbol is SYM_BASE, SYM_SEP and SYM_METHOD, between which
     a generic instance puts its type arguments; the first N_RECV_GENERICS
     generic parameters are those of the receiver.  */
  std::string sym_base, sym_sep, sym_method;
  size_t n_recv_generics = 0;
  /* The receiver's type arguments, where a method of a generic type has
     type parameters of its own, which its instances lack yet.  */
  std::string sym_recv_args;
  /* The symbol of an exported function without @[export].  */
  std::string v_symbol;
  /* Generic instantiation.  */
  FnInfo *generic_of = nullptr;
  std::map<std::string, VType *> subst;
  std::map<std::string, FnInfo *> instances;
  std::vector<std::string> generic_params;
  /* Code generation.  */
  tree fndecl = NULL_TREE;
  bool body_emitted = false;
  bool emit_body = false;	/* Body is compiled into this object.  */
  bool is_comdat = false;
};

/* Per-file import scope.  */
struct FileScope
{
  std::map<std::string, Module *> aliases;
  std::map<std::string, std::pair<Module *, std::string> > symbols;
  /* The modules whose public symbols are all imported (see
     ImportDecl::all_symbols).  */
  std::vector<Module *> all_of;
};

/* Add to FS's symbols NAME, if one of the modules whose symbols it
   imports all has it in public.  */
void import_symbol (FileScope &fs, const std::string &name);

struct Module
{
  std::string path;
  std::string name;
  std::string cprefix;
  std::string dir;
  std::vector<FileUnit *> files;
  std::map<std::string, VType *> types;
  std::map<std::string, FnInfo *> fns;
  /* The compile-time functions that return types.  */
  std::map<std::string, FnDecl *> type_fns;
  std::map<std::string, ConstInfo *> consts;
  std::map<std::string, GlobalInfo *> globals;
  /* The C functions that the module declares itself.  */
  std::map<std::string, FnInfo *> c_fns;
  std::vector<FnInfo *> all_fns;	/* Including methods.  */
  std::vector<Module *> deps;
  bool is_current = false;
  bool collected = false;
  bool resolved = false;
  bool loading = false;
  bool has_init_fn = false;
  bool has_cleanup_fn = false;
  tree init_decl = NULL_TREE;
  bool strict_map_index = false;
  /* Found in a V library directory (compiled into libv).  */
  bool is_vlib = false;
};

/* The compilation state.  */
struct Compiler
{
  std::map<std::string, Module *> modules;
  /* The names of the methods that have type parameters of their own.  */
  std::set<std::string> generic_methods;
  std::vector<Module *> module_order;
  Module *builtin = nullptr;
  Module *current = nullptr;
  std::map<FileUnit *, FileScope> scopes;
  std::map<std::string, FnInfo *> c_fns;
  std::map<std::string, VType *> c_types;
  std::map<std::string, GlobalInfo *> c_globals;
  std::vector<std::string> search_dirs;
  /* Whether each of search_dirs holds the V library, whose modules are
     compiled into libv: a default directory, or one that provides the
     builtin module (-nostdinc -I DIR).  */
  std::vector<bool> lib_dirs;
  /* How many of search_dirs the command line or the program gives: the
     others are the default ones, which hold libv.  */
  size_t n_user_dirs = 0;
  /* Work lists.  */
  std::vector<FnInfo *> pending_bodies;
  std::vector<tree> init_stmts;
  bool has_main = false;
};

extern Compiler comp;

/* v-module.cc */
/* Load module PATH, imported in a file of directory IMPORTER, if any.  */
bool nested_module_file_p (FileUnit *fu);
bool module_in_libv (Module *m);
Module *load_module (const std::string &path, location_t loc,
		     const std::string &importer = "");
Module *load_module_declaring_global (const std::string &name,
				      location_t loc);
bool program_declares_global (const std::string &name);
FnInfo *find_c_fn (Module *m, const std::string &name);
FnInfo *c_receiver_method (FnInfo *f, bool ref);
Module *find_module_for_file (FileUnit *fu);
void collect_module_decls (Module *m);
FileScope &file_scope (FileUnit *fu);
/* Refuse to export a V function or global as NAME, of the C library or of the
   run time (v-cnames.cc).  */
void check_export_name (const std::string &name, location_t loc);
void check_exports ();
void check_declared_name (FileUnit *fu, const std::string &name,
			  const char *what, location_t loc, bool type);
void check_parameter_name (FileUnit *fu, const std::string &name,
			   location_t loc);
void check_declared_names (Module *m);
/* Check what the module M declares, whether it is used or not (v-check.cc).
   False if the rest of the compilation cannot go on with it.  */
bool check_declarations (Module *m);
/* Whether the attribute NAME, used in the file FU of the module M, has a
   schema.  */
bool attribute_schema (Module *m, FileUnit *fu, const std::string &name);
bool eval_static_condition (Expr *e);
bool comptime_ident_true (const std::string &name, bool is_custom,
			  bool *known = nullptr);
std::string target_os_name ();
bool closure_thunks_p ();

/* Type resolution in a context.  */
struct FnCtx;

struct TypeCtx
{
  Module *mod = nullptr;
  FileUnit *file = nullptr;
  const std::map<std::string, VType *> *subst = nullptr;
  /* The structs declared in the function.  */
  const std::map<std::string, VType *> *locals = nullptr;
  /* The function whose expressions `typeof(expr)` types name.  */
  FnCtx *fc = nullptr;
};

/* The type that `typeof(E)`, written as a type at LOC, names in FC.  */
VType *typeof_type (FnCtx &fc, Expr *e, location_t loc);
VType *type_argument (FnCtx &fc, TypeRef *t);
VType *comptime_fn_type (TypeRef *t, const TypeCtx &ctx);
/* Whether anonymous structs may use type parameters, as those that a
   compile-time function returns do.  */
extern bool anon_type_params_ok;
/* The anonymous struct, or union with IS_UNION, of FIELDS, public and mutable
   ones: the same type for the same fields.  */
VType *anon_struct_of (const std::vector<std::pair<std::string, VType *> >
		       &fields, bool is_union);

VType *resolve_type (TypeRef *t, const TypeCtx &ctx);
VType *lookup_type_name (const std::string &mod_alias,
			 const std::string &name, const TypeCtx &ctx,
			 location_t loc, bool quiet = false);
VType *instantiate_struct (VType *tmpl, const std::vector<VType *> &args,
			   location_t loc);
VType *substitute (VType *t, const std::map<std::string, VType *> &subst);
void resolve_struct (VType *t);
void resolve_alias (VType *t);
/* GCC builtins that `C.` functions of the same name map to.  */
extern std::map<std::string, tree> c_builtins;
void resolve_enum (VType *t);
void resolve_iface (VType *t);
void resolve_fn (FnInfo *f);
const std::vector<VType *> &sum_variants (VType *t);
const std::vector<std::string> &sum_variant_names (VType *t);
std::string variant_type_name (VType *t, const std::string &name);
FnInfo *find_method (VType *t, const std::string &name, VType **found_on,
		     std::vector<std::string> *embed_path = nullptr);
FnInfo *instantiate_fn (FnInfo *g, const std::vector<VType *> &targs,
			location_t loc);
ConstInfo *find_const (Module *m, const std::string &name);
void resolve_const (ConstInfo *c);
long long const_int_value (Expr *e, const TypeCtx &ctx, bool *ok);
/* The index of the value of the enum T that NAME, with its `@' if any,
   refers to, or -1.  An enum may have both `none' and `@none', which each
   refer to their own; one that has either goes by both names.  */
int enum_value_index (VType *t, const std::string &name);
/* NAME as a part of a symbol, whose `@' the assembler would take for that of
   a symbol version.  */
std::string symbol_part (const std::string &name);
/* NAME without its `@', if it has one.  */
std::string plain_name (const std::string &name);
/* MUT_ARG: for an argument that is `mut`.  */
/* Whether the module A uses the module B, itself or through others.  */
bool module_uses_p (Module *a, Module *b);
/* Whether an interface of the module IFACE may be implemented by what the
   module OF keeps private: not if OF does not know of it.  */
bool private_implements_p (Module *of, Module *iface);
/* The modules whose interfaces what the module OF keeps private may
   implement, each between newlines.  */
std::string modules_known_to (Module *of);
/* Report the type T, of another module than M, at LOC if it is private.
   Returns false then.  */
bool check_type_visible (Module *m, VType *t, location_t loc);
bool embedded_in_union_p (VType *t, const std::vector<std::string> &path);
FnInfo *own_next (VType *t);
bool same_type (VType *a, VType *b);
bool type_implements (VType *t, VType *iface, std::string *why = nullptr,
		      bool mut_arg = false);
bool iface_embeds_p (VType *t, VType *iface, int depth = 0);
bool takes_shared_p (const FnDecl *fd);
void value_params (const FnInfo *f, std::vector<VType *> &ps,
		   std::vector<bool> &muts);

/* v-lower.cc: code generation.  */
tree get_fn_decl (FnInfo *f);
void lower_module (Module *m);
void emit_pending ();
tree make_string_cst (const std::string &s);
tree build_v_string (const std::string &s);
tree build_v_string_from (tree ptr, tree len, bool is_lit);
tree runtime_fn (const char *name);
tree get_typeinfo (VType *t);
tree get_itab (VType *concrete, VType *iface);
tree get_str_fn (VType *t);
tree get_eq_fn (VType *t);
tree gen_str_fn (VType *t);
tree gen_eq_fn (VType *t);
tree build_call_n (tree fn, int n, ...);
tree build_call_vec_v (tree fn, vec<tree, va_gc> *args);
tree int_cst (VType *t, long long v);
tree size_cst (long long v);
tree isize_cst (long long v);
tree build_alloc (tree size, bool noscan = false, tree type = NULL_TREE);
tree build_heap_copy (tree value);
tree zero_value (VType *t);
std::string mangle_type (VType *t);
std::string symbol_type_name (VType *t);
std::string type_arg_symbol_name (const std::string &n);

/* Deprecations.  */
void report_deprecation (location_t loc, const char *kind,
			 const std::string &name, const Attrs &attrs);
void check_deprecation_attrs (const Attrs &attrs);

tree mutable_global (const std::string &name, tree type);
tree build_module_init_call (Module *m);

/* Diagnostics helper: suppress cascades involving poison types.  */
bool is_error (VType *t);

/* v-ctfe.cc: compile-time evaluation.  */
void ctfe_collect (Module *m);
void ctfe_run (Module *m);
void ctfe_emit_child (Module *m);
bool ctfe_child_mode ();
bool ctfe_int_value (Expr *e, long long *v);

/* The V name of the function with assembler name SYMBOL, or NULL.  */
const char *v_display_name (const char *symbol);

} // namespace vfe

#endif /* GCC_V_FRONTEND_H */
