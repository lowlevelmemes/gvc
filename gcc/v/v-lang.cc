/* v-lang.cc -- Language hooks of the V front end.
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
#include "toplev.h"
#include "langhooks.h"
#include "langhooks-def.h"
#include "target.h"
#include "stringpool.h"
#include "debug.h"
#include "opts.h"
#include "stor-layout.h"
#include "convert.h"
#include "fold-const.h"
#include "cgraph.h"
#include "gimplify.h"
#include "builtins.h"
#include "common/common-target.h"
#include "v-frontend.h"

/* Types expected by gcc's garbage collector.  */

struct GTY(()) lang_type
{
  int dummy;
};

struct GTY(()) lang_decl
{
  int dummy;
};

struct GTY(()) lang_identifier
{
  struct tree_identifier common;
};

struct GTY(()) language_function
{
  int dummy;
};

union GTY((desc ("TREE_CODE (&%h.generic) == IDENTIFIER_NODE"),
	   chain_next ("CODE_CONTAINS_STRUCT (TREE_CODE (&%h.generic), "
		       "TS_COMMON) ? ((union lang_tree_node *) TREE_CHAIN "
		       "(&%h.generic)) : NULL"))) lang_tree_node
{
  union tree_node GTY((tag ("0"),
		       desc ("tree_node_structure (&%h)"))) generic;
  struct lang_identifier GTY ((tag ("1"))) identifier;
};

/* Global declarations of the translation unit, kept alive for the garbage
   collector.  */
static GTY(()) vec<tree, va_gc> *v_global_decls;
static GTY(()) tree v_translation_unit;

namespace vfe {
Options opts;
std::map<std::string, tree> c_builtins;

void
add_global_decl (tree decl)
{
  vec_safe_push (v_global_decls, decl);
}

tree
translation_unit_decl ()
{
  if (!v_translation_unit)
    {
      v_translation_unit = build_translation_unit_decl (NULL_TREE);
      debug_hooks->register_main_translation_unit (v_translation_unit);
    }
  return v_translation_unit;
}
} // namespace vfe

#undef LANG_HOOKS_NAME
#define LANG_HOOKS_NAME "GNU V"


/* Declare the GCC builtin CODE as NAME, with library name LIBNAME, unless
   build_common_builtin_nodes or the target already did, and make `C.`
   declarations of NAME and LIBNAME use it.  The middle end may build calls
   to it too, as with the C front end: it counts the iterations of a loop
   that clears the bits of a value one by one with popcount, for example.  */

static tree
v_def_builtin (enum built_in_function code, const char *name,
	       const char *libname, tree type, bool const_p)
{
  tree d = builtin_decl_explicit (code);
  if (!d)
    {
      d = add_builtin_function (name, type, code, BUILT_IN_NORMAL, libname,
				NULL_TREE);
      if (const_p)
	TREE_READONLY (d) = 1;
      TREE_NOTHROW (d) = 1;
      set_builtin_decl (code, d, true);
    }
  vfe::c_builtins[name] = d;
  if (libname)
    vfe::c_builtins[libname] = d;
  return d;
}

/* The builtins that `C.` declarations of math and bit functions map to,
   so that they are expanded inline where the target can (sqrt, fabs,
   popcount...) and constant folded, and the __atomic builtins behind the
   C.atomic_* functions.  */

static void
v_define_builtins (void)
{
  tree d = double_type_node, f = float_type_node;
  tree d_d = build_function_type_list (d, d, NULL_TREE);
  tree f_f = build_function_type_list (f, f, NULL_TREE);
  tree d_dd = build_function_type_list (d, d, d, NULL_TREE);
  tree f_ff = build_function_type_list (f, f, f, NULL_TREE);
  tree d_ddd = build_function_type_list (d, d, d, d, NULL_TREE);
  tree f_fff = build_function_type_list (f, f, f, f, NULL_TREE);
#define V_MATH1(CODE, NAME) \
  v_def_builtin (BUILT_IN_##CODE, "__builtin_" NAME, NAME, d_d, true); \
  v_def_builtin (BUILT_IN_##CODE##F, "__builtin_" NAME "f", NAME "f", f_f, true);
#define V_MATH2(CODE, NAME) \
  v_def_builtin (BUILT_IN_##CODE, "__builtin_" NAME, NAME, d_dd, true); \
  v_def_builtin (BUILT_IN_##CODE##F, "__builtin_" NAME "f", NAME "f", f_ff, true);
  V_MATH1 (SQRT, "sqrt")
  V_MATH1 (FABS, "fabs")
  V_MATH1 (FLOOR, "floor")
  V_MATH1 (CEIL, "ceil")
  V_MATH1 (TRUNC, "trunc")
  V_MATH1 (ROUND, "round")
  V_MATH1 (RINT, "rint")
  V_MATH1 (NEARBYINT, "nearbyint")
  V_MATH1 (SIN, "sin")
  V_MATH1 (COS, "cos")
  V_MATH1 (TAN, "tan")
  V_MATH1 (ASIN, "asin")
  V_MATH1 (ACOS, "acos")
  V_MATH1 (ATAN, "atan")
  V_MATH1 (SINH, "sinh")
  V_MATH1 (COSH, "cosh")
  V_MATH1 (TANH, "tanh")
  V_MATH1 (ASINH, "asinh")
  V_MATH1 (ACOSH, "acosh")
  V_MATH1 (ATANH, "atanh")
  V_MATH1 (EXP, "exp")
  V_MATH1 (EXP2, "exp2")
  V_MATH1 (EXPM1, "expm1")
  V_MATH1 (LOG, "log")
  V_MATH1 (LOG2, "log2")
  V_MATH1 (LOG10, "log10")
  V_MATH1 (LOG1P, "log1p")
  V_MATH1 (CBRT, "cbrt")
  V_MATH2 (POW, "pow")
  V_MATH2 (ATAN2, "atan2")
  V_MATH2 (HYPOT, "hypot")
  V_MATH2 (FMOD, "fmod")
  V_MATH2 (COPYSIGN, "copysign")
  V_MATH2 (FMIN, "fmin")
  V_MATH2 (FMAX, "fmax")
#undef V_MATH1
#undef V_MATH2
  v_def_builtin (BUILT_IN_FMA, "__builtin_fma", "fma", d_ddd, true);
  v_def_builtin (BUILT_IN_FMAF, "__builtin_fmaf", "fmaf", f_fff, true);

  /* Bit operations, on unsigned long long, unsigned long and unsigned int:
     the middle end picks the one whose argument has the precision of the
     value it counts the bits of.  */
  tree ull = long_long_unsigned_type_node, ul = long_unsigned_type_node;
  tree ui = unsigned_type_node;
  tree i_ull = build_function_type_list (integer_type_node, ull, NULL_TREE);
  tree i_ul = build_function_type_list (integer_type_node, ul, NULL_TREE);
  tree i_ui = build_function_type_list (integer_type_node, ui, NULL_TREE);
  v_def_builtin (BUILT_IN_POPCOUNTLL, "__builtin_popcountll", NULL, i_ull, true);
  v_def_builtin (BUILT_IN_CLZLL, "__builtin_clzll", NULL, i_ull, true);
  v_def_builtin (BUILT_IN_CTZLL, "__builtin_ctzll", NULL, i_ull, true);
  v_def_builtin (BUILT_IN_POPCOUNTL, "__builtin_popcountl", NULL, i_ul, true);
  v_def_builtin (BUILT_IN_CLZL, "__builtin_clzl", NULL, i_ul, true);
  v_def_builtin (BUILT_IN_CTZL, "__builtin_ctzl", NULL, i_ul, true);
  v_def_builtin (BUILT_IN_POPCOUNT, "__builtin_popcount", NULL, i_ui, true);
  v_def_builtin (BUILT_IN_CLZ, "__builtin_clz", NULL, i_ui, true);
  v_def_builtin (BUILT_IN_CTZ, "__builtin_ctz", NULL, i_ui, true);
  tree u16 = unsigned_intHI_type_node, u32 = unsigned_intSI_type_node;
  tree u64 = unsigned_intDI_type_node;
  v_def_builtin (BUILT_IN_BSWAP16, "__builtin_bswap16", NULL,
		 build_function_type_list (u16, u16, NULL_TREE), true);
  v_def_builtin (BUILT_IN_BSWAP32, "__builtin_bswap32", NULL,
		 build_function_type_list (u32, u32, NULL_TREE), true);
  v_def_builtin (BUILT_IN_BSWAP64, "__builtin_bswap64", NULL,
		 build_function_type_list (u64, u64, NULL_TREE), true);

  /* The frames of the stack, for code that walks or scans it, such as a
     garbage collector: __builtin_unwind_init saves the registers that a
     function preserves for its caller in its frame.  */
  tree vp_ui = build_function_type_list (ptr_type_node, unsigned_type_node,
					 NULL_TREE);
  v_def_builtin (BUILT_IN_FRAME_ADDRESS, "__builtin_frame_address", NULL,
		 vp_ui, false);
  v_def_builtin (BUILT_IN_RETURN_ADDRESS, "__builtin_return_address", NULL,
		 vp_ui, false);
  v_def_builtin (BUILT_IN_UNWIND_INIT, "__builtin_unwind_init", NULL,
		 build_function_type_list (void_type_node, NULL_TREE), false);

  /* The __atomic builtins, for 1, 2, 4, 8 and 16 byte objects.  */
  tree vptr = build_pointer_type (build_qualified_type (void_type_node,
							 TYPE_QUAL_VOLATILE));
  tree cvptr = build_pointer_type
    (build_qualified_type (void_type_node,
			  TYPE_QUAL_VOLATILE | TYPE_QUAL_CONST));
  tree it = integer_type_node;
  for (int i = 0; i < 5; i++)
    {
      int bytes = 1 << i;
      tree n = build_nonstandard_integer_type (bytes * BITS_PER_UNIT, 1);
      if (bytes == 16 && !targetm.scalar_mode_supported_p (TImode))
	break;
      char name[64];
#define V_ATOMIC(CODE, STEM, TYPE) \
      snprintf (name, sizeof name, "__atomic_" STEM "_%d", bytes); \
      v_def_builtin ((enum built_in_function) (BUILT_IN_ATOMIC_##CODE##_1 + i), \
		     ggc_strdup (name), NULL, TYPE, false);
      V_ATOMIC (LOAD, "load",
		build_function_type_list (n, cvptr, it, NULL_TREE))
      V_ATOMIC (STORE, "store",
		build_function_type_list (void_type_node, vptr, n, it,
					  NULL_TREE))
      tree rmw = build_function_type_list (n, vptr, n, it, NULL_TREE);
      V_ATOMIC (EXCHANGE, "exchange", rmw)
      V_ATOMIC (COMPARE_EXCHANGE, "compare_exchange",
		build_function_type_list (boolean_type_node, vptr,
					  ptr_type_node, n, boolean_type_node,
					  it, it, NULL_TREE))
      V_ATOMIC (FETCH_ADD, "fetch_add", rmw)
      V_ATOMIC (FETCH_SUB, "fetch_sub", rmw)
      V_ATOMIC (FETCH_AND, "fetch_and", rmw)
      V_ATOMIC (FETCH_OR, "fetch_or", rmw)
      V_ATOMIC (FETCH_XOR, "fetch_xor", rmw)
      V_ATOMIC (ADD_FETCH, "add_fetch", rmw)
      V_ATOMIC (SUB_FETCH, "sub_fetch", rmw)
#undef V_ATOMIC
    }
  v_def_builtin (BUILT_IN_ATOMIC_THREAD_FENCE, "__atomic_thread_fence", NULL,
		 build_function_type_list (void_type_node, it, NULL_TREE),
		 false);
  v_def_builtin (BUILT_IN_ATOMIC_SIGNAL_FENCE, "__atomic_signal_fence", NULL,
		 build_function_type_list (void_type_node, it, NULL_TREE),
		 false);
}

static bool
v_langhook_init (void)
{
  build_common_tree_nodes (false);

  /* Set the type of size_t.  */
  if (TYPE_MODE (long_unsigned_type_node) == ptr_mode)
    size_type_node = long_unsigned_type_node;
  else if (TYPE_MODE (long_long_unsigned_type_node) == ptr_mode)
    size_type_node = long_long_unsigned_type_node;
  else
    size_type_node = long_unsigned_type_node;

  void_list_node = build_tree_list (NULL_TREE, void_type_node);

  targetm.init_builtins ();
  build_common_builtin_nodes ();

  /* Builtins the front end uses that build_common_builtin_nodes does not
     always declare.  */
  if (!builtin_decl_explicit_p (BUILT_IN_EXPECT))
    {
      tree ft = build_function_type_list (long_integer_type_node,
					  long_integer_type_node,
					  long_integer_type_node, NULL_TREE);
      tree d = add_builtin_function ("__builtin_expect", ft, BUILT_IN_EXPECT,
				     BUILT_IN_NORMAL, "__builtin_expect",
				     NULL_TREE);
      TREE_READONLY (d) = 1;
      TREE_NOTHROW (d) = 1;
      set_builtin_decl (BUILT_IN_EXPECT, d, true);
    }
  if (!builtin_decl_explicit_p (BUILT_IN_MEMCMP))
    {
      tree ft = build_function_type_list (integer_type_node, const_ptr_type_node,
					  const_ptr_type_node, size_type_node,
					  NULL_TREE);
      tree d = add_builtin_function ("__builtin_memcmp", ft, BUILT_IN_MEMCMP,
				     BUILT_IN_NORMAL, "memcmp", NULL_TREE);
      TREE_NOTHROW (d) = 1;
      set_builtin_decl (BUILT_IN_MEMCMP, d, true);
    }

  v_define_builtins ();

  if (flag_exceptions)
    using_eh_for_cleanups ();

  vfe::init_types ();
  return true;
}

#undef LANG_HOOKS_INIT
#define LANG_HOOKS_INIT v_langhook_init

static unsigned int
v_langhook_option_lang_mask (void)
{
  return CL_V;
}

#undef LANG_HOOKS_OPTION_LANG_MASK
#define LANG_HOOKS_OPTION_LANG_MASK v_langhook_option_lang_mask

static void
v_langhook_init_options_struct (struct gcc_options *opts)
{
  /* V integer arithmetic wraps on overflow.  */
  opts->x_flag_wrapv = 1;
  /* V checks indexes and assertions unless told otherwise
     (-fno-bounds-check, -fno-assert).  */
  opts->x_flag_bounds_check = 1;
  opts->x_flag_assert = 1;
  /* V code converts pointers freely in unsafe code.  */
  opts->x_flag_strict_aliasing = 0;
  /* No exceptions unless panics need unwinding.  */
  /* Panics unwind the stack with the exception machinery, running the
     pending defers, when the program calls recover().  */
  opts->x_flag_exceptions = 1;
  /* Keep frame pointers out of the way; defaults are fine.  */
  opts->x_flag_errno_math = 0;
}

#undef LANG_HOOKS_INIT_OPTIONS_STRUCT
#define LANG_HOOKS_INIT_OPTIONS_STRUCT v_langhook_init_options_struct

static void
v_langhook_init_options (unsigned int, cl_decoded_option *)
{
}

#undef LANG_HOOKS_INIT_OPTIONS
#define LANG_HOOKS_INIT_OPTIONS v_langhook_init_options

static bool
v_langhook_handle_option (size_t scode, const char *arg,
			  HOST_WIDE_INT value, int kind ATTRIBUTE_UNUSED,
			  location_t loc ATTRIBUTE_UNUSED,
			  const struct cl_option_handlers *handlers
			  ATTRIBUTE_UNUSED)
{
  enum opt_code code = (enum opt_code) scode;
  switch (code)
    {
    case OPT_I:
      vfe::opts.import_paths.push_back (arg);
      return true;
    case OPT_D:
      {
	std::string s (arg);
	size_t eq = s.find ('=');
	if (eq == std::string::npos)
	  vfe::opts.defines[s] = "true";
	else
	  vfe::opts.defines[s.substr (0, eq)] = s.substr (eq + 1);
	return true;
      }
    case OPT_iprefix:
      vfe::opts.iprefix = arg;
      return true;
    case OPT_imultilib:
      vfe::opts.imultilib = arg;
      return true;
    case OPT_nostdinc:
      vfe::opts.nostdinc = true;
      return true;
    case OPT_ffreestanding:
      vfe::opts.freestanding = value != 0;
      return true;
    case OPT_fhosted:
      vfe::opts.freestanding = value == 0;
      return true;
    case OPT_Wall:
    case OPT_Wextra:
    case OPT_Wunused_variable:
      return true;
    default:
      return true;
    }
}

#undef LANG_HOOKS_HANDLE_OPTION
#define LANG_HOOKS_HANDLE_OPTION v_langhook_handle_option

static bool
v_langhook_post_options (const char **pfilename ATTRIBUTE_UNUSED)
{
  /* No psABI change warnings for V.  */
  warn_psabi = 0;
  if (flag_excess_precision == EXCESS_PRECISION_DEFAULT)
    flag_excess_precision = EXCESS_PRECISION_STANDARD;
  /* Freestanding programs need not link an unwinder: without
     -fexceptions, panics do not run the pending defers.  */
  if (vfe::opts.freestanding && !global_options_set.x_flag_exceptions)
    flag_exceptions = 0;
  /* A frame larger than the guard page of the stack must not step over
     it: a stack overflow ends the program.  */
  if (!vfe::opts.freestanding && !flag_v_issue_compatible
      && !global_options_set.x_flag_stack_clash_protection)
    flag_stack_clash_protection = 1;
  /* Globals are visible in every module with the official V compiler.  */
  if (flag_v_issue_compatible
      && !global_options_set.x_flag_v_unscoped_globals)
    flag_v_unscoped_globals = 1;
  /* The official V compiler always reports a variable that has the name
     of a constant or of a function, which -Wshadow does by default (see
     check_shadowing).  */
  if (!global_options_set.x_warn_shadow)
    warn_shadow = 1;
  /* Tail calls interfere with nothing in V.  */
  return false;
}

#undef LANG_HOOKS_POST_OPTIONS
#define LANG_HOOKS_POST_OPTIONS v_langhook_post_options

static void
v_langhook_parse_file (void)
{
  vfe::compile_files (num_in_fnames, in_fnames);

  /* Hand the global declarations to the middle end.  */
  if (v_global_decls)
    {
      unsigned n = v_global_decls->length ();
      if (n)
	wrapup_global_declarations (v_global_decls->address (), n);
    }
}

#undef LANG_HOOKS_PARSE_FILE
#define LANG_HOOKS_PARSE_FILE v_langhook_parse_file

static tree
v_langhook_type_for_size (unsigned int bits, int unsignedp)
{
  tree type;
  if (unsignedp)
    {
      if (bits == INT_TYPE_SIZE)
	type = unsigned_type_node;
      else if (bits == CHAR_TYPE_SIZE)
	type = unsigned_char_type_node;
      else if (bits == SHORT_TYPE_SIZE)
	type = short_unsigned_type_node;
      else if (bits == LONG_TYPE_SIZE)
	type = long_unsigned_type_node;
      else if (bits == LONG_LONG_TYPE_SIZE)
	type = long_long_unsigned_type_node;
      else
	type = make_unsigned_type (bits);
    }
  else
    {
      if (bits == INT_TYPE_SIZE)
	type = integer_type_node;
      else if (bits == CHAR_TYPE_SIZE)
	type = signed_char_type_node;
      else if (bits == SHORT_TYPE_SIZE)
	type = short_integer_type_node;
      else if (bits == LONG_TYPE_SIZE)
	type = long_integer_type_node;
      else if (bits == LONG_LONG_TYPE_SIZE)
	type = long_long_integer_type_node;
      else
	type = make_signed_type (bits);
    }
  return type;
}

#undef LANG_HOOKS_TYPE_FOR_SIZE
#define LANG_HOOKS_TYPE_FOR_SIZE v_langhook_type_for_size

static tree
v_langhook_type_for_mode (machine_mode mode, int unsignedp)
{
  tree type;
  /* Go has the same code; this is needed for vector modes etc.  */
  enum mode_class mc = GET_MODE_CLASS (mode);
  if (mc == MODE_INT)
    return v_langhook_type_for_size (GET_MODE_BITSIZE (mode).to_constant (),
				     unsignedp);
  else if (mc == MODE_VECTOR_INT || mc == MODE_VECTOR_FLOAT)
    {
      machine_mode inner = GET_MODE_INNER (mode);
      tree inner_type = (GET_MODE_CLASS (inner) == MODE_INT
			 ? v_langhook_type_for_size
			     (GET_MODE_BITSIZE (inner).to_constant (), unsignedp)
			 : (inner == SFmode ? float_type_node
			    : inner == DFmode ? double_type_node : NULL_TREE));
      if (inner_type == NULL_TREE)
	return NULL_TREE;
      return build_vector_type_for_mode (inner_type, mode);
    }
  else if (mc == MODE_FLOAT)
    {
      if (mode == TYPE_MODE (float_type_node))
	return float_type_node;
      if (mode == TYPE_MODE (double_type_node))
	return double_type_node;
      if (mode == TYPE_MODE (long_double_type_node))
	return long_double_type_node;
      for (int i = 0; i < NUM_FLOATN_NX_TYPES; i++)
	if (FLOATN_NX_TYPE_NODE (i) != NULL_TREE
	    && mode == TYPE_MODE (FLOATN_NX_TYPE_NODE (i)))
	  return FLOATN_NX_TYPE_NODE (i);
    }
  else if (mc == MODE_COMPLEX_FLOAT)
    {
      if (mode == TYPE_MODE (complex_float_type_node))
	return complex_float_type_node;
      if (mode == TYPE_MODE (complex_double_type_node))
	return complex_double_type_node;
      if (mode == TYPE_MODE (complex_long_double_type_node))
	return complex_long_double_type_node;
    }
  else if (mc == MODE_PARTIAL_INT)
    {
      type = make_node (INTEGER_TYPE);
      TYPE_PRECISION (type) = GET_MODE_PRECISION (mode).to_constant ();
      TYPE_UNSIGNED (type) = unsignedp;
      SET_TYPE_MODE (type, mode);
      return type;
    }
  if (COMPLEX_MODE_P (mode))
    return NULL_TREE;
  if (mode == TYPE_MODE (boolean_type_node))
    return boolean_type_node;
  return NULL_TREE;
}

#undef LANG_HOOKS_TYPE_FOR_MODE
#define LANG_HOOKS_TYPE_FOR_MODE v_langhook_type_for_mode

static bool
v_langhook_global_bindings_p (void)
{
  return current_function_decl == NULL_TREE;
}

#undef LANG_HOOKS_GLOBAL_BINDINGS_P
#define LANG_HOOKS_GLOBAL_BINDINGS_P v_langhook_global_bindings_p

static tree
v_langhook_pushdecl (tree decl)
{
  if (!DECL_CONTEXT (decl))
    DECL_CONTEXT (decl) = vfe::translation_unit_decl ();
  return decl;
}

#undef LANG_HOOKS_PUSHDECL
#define LANG_HOOKS_PUSHDECL v_langhook_pushdecl

static tree
v_langhook_getdecls (void)
{
  return NULL_TREE;
}

#undef LANG_HOOKS_GETDECLS
#define LANG_HOOKS_GETDECLS v_langhook_getdecls

static int
v_langhook_gimplify_expr (tree *, gimple_seq *, gimple_seq *)
{
  return GS_UNHANDLED;
}

#undef LANG_HOOKS_GIMPLIFY_EXPR
#define LANG_HOOKS_GIMPLIFY_EXPR v_langhook_gimplify_expr

static const char *
v_langhook_decl_printable_name (tree decl, int kind ATTRIBUTE_UNUSED)
{
  tree name = DECL_NAME (decl);
  if (name == NULL_TREE)
    return "<unnamed>";
  if (TREE_CODE (decl) == FUNCTION_DECL)
    if (const char *v = vfe::v_display_name (IDENTIFIER_POINTER (name)))
      return v;
  return IDENTIFIER_POINTER (name);
}

#undef LANG_HOOKS_DECL_PRINTABLE_NAME
#define LANG_HOOKS_DECL_PRINTABLE_NAME v_langhook_decl_printable_name

static bool
v_langhook_complain_wrong_lang_p (const struct cl_option *)
{
  return false;
}

#undef LANG_HOOKS_COMPLAIN_WRONG_LANG_P
#define LANG_HOOKS_COMPLAIN_WRONG_LANG_P v_langhook_complain_wrong_lang_p

static alias_set_type
v_langhook_get_alias_set (tree)
{
  /* V allows converting between pointer types freely in unsafe code, so
     assume everything may alias everything else.  */
  return 0;
}

#undef LANG_HOOKS_GET_ALIAS_SET
#define LANG_HOOKS_GET_ALIAS_SET v_langhook_get_alias_set

static GTY(()) tree v_eh_personality_decl;

static tree
v_langhook_eh_personality (void)
{
  if (v_eh_personality_decl == NULL_TREE)
    v_eh_personality_decl = build_personality_function ("gcc");
  return v_eh_personality_decl;
}

#undef LANG_HOOKS_EH_PERSONALITY
#define LANG_HOOKS_EH_PERSONALITY v_langhook_eh_personality

static const char *
v_langhook_get_sarif_source_language (const char *)
{
  return "v";
}

#undef LANG_HOOKS_GET_SARIF_SOURCE_LANGUAGE
#define LANG_HOOKS_GET_SARIF_SOURCE_LANGUAGE \
  v_langhook_get_sarif_source_language

/* Create an expression whose value is that of EXPR converted to TYPE.  */

tree
convert (tree type, tree expr)
{
  if (type == error_mark_node || expr == error_mark_node
      || TREE_TYPE (expr) == error_mark_node)
    return error_mark_node;

  if (type == TREE_TYPE (expr))
    return expr;

  if (TYPE_MAIN_VARIANT (type) == TYPE_MAIN_VARIANT (TREE_TYPE (expr)))
    return fold_convert (type, expr);

  switch (TREE_CODE (type))
    {
    case VOID_TYPE:
    case BOOLEAN_TYPE:
      return fold_convert (type, expr);
    case INTEGER_TYPE:
    case ENUMERAL_TYPE:
      return fold (convert_to_integer (type, expr));
    case POINTER_TYPE:
      return fold (convert_to_pointer (type, expr));
    case REAL_TYPE:
      return fold (convert_to_real (type, expr));
    case COMPLEX_TYPE:
      return fold (convert_to_complex (type, expr));
    case RECORD_TYPE:
    case UNION_TYPE:
    case ARRAY_TYPE:
      return fold_build1 (VIEW_CONVERT_EXPR, type, expr);
    default:
      break;
    }

  gcc_unreachable ();
}

struct lang_hooks lang_hooks = LANG_HOOKS_INITIALIZER;

#include "gt-v-v-lang.h"
#include "gtype-v.h"
