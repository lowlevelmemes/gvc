/* v-builtins.cc -- Declarations of the V run-time library functions.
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
#include "attribs.h"
#include "v-lower.h"

namespace vfe {

/* The run-time library interface.  Each entry gives the return type and
   the parameter types with one letter per type:

     V void      P void *      I V int (pointer width)    i C int
     B bool      S string      A array (by value)         a array *
     F double    f float       L int64                    U uint64
     u uint32    c const char *  p void ** (pointer to pointer)
     T int128    t uint128

   A leading `!' marks a function that does not return.  This table is the
   ABI contract with libv/runtime/v.h.  */

struct RtDecl
{
  const char *name;
  const char *sig;
};

static const RtDecl rt_table[] = {
  /* Memory.  */
  { "__v_alloc", "P:I" },
  { "__v_alloc_noscan", "P:I" },
  { "__v_realloc", "P:PII" },
  { "__v_free", "V:P" },
  { "__v_memdup", "P:PI" },
  { "__v_closure_alloc", "P:I" },
  { "__v_closure_new", "P:PP" },
  { "__v_closure_release", "V:P" },
  /* Start up and shut down.  */
  { "__v_rt_init", "V:ipi" },
  { "__v_rt_cleanup", "V:" },
  { "__v_register_cleanup", "V:P" },
  /* Panics and output.  */
  { "__v_panic", "!V:S" },
  { "__v_panic_at", "!V:SSIS" },
  { "__v_recover", "B:BP" },
  { "__v_panic_current", "P:" },
  { "__v_panic_recovered", "B:" },
  { "__v_panic_end", "V:P" },
  { "__v_panic_resume", "!V:" },
  { "__v_panic_index", "!V:IIi" },
  { "__v_panic_slice", "!V:III" },
  { "__v_panic_substr", "!V:IIS" },
  { "__v_panic_div0", "!V:" },
  { "__v_panic_mod0", "!V:" },
  { "__v_str_enter", "i:P" },
  { "__v_str_leave", "V:P" },
  { "__v_panic_as", "!V:SS" },
  { "__v_panic_as_iface", "!V:PS" },
  { "__v_iface_type_idx", "I:P" },
  { "__v_panic_none", "!V:S" },
  { "__v_panic_err", "!V:SS" },
  { "__v_exit", "!V:i" },
  { "__v_print", "V:Sii" },
  { "__v_assert_failed", "V:SISSSSSSSi" },
  /* Compile-time evaluation helper programs (-fv-ctfe).  */
  { "__v_ctfe_req", "V:I" },
  { "__v_ctfe_done", "V:I" },
  { "__v_ctfe_i", "V:L" },
  { "__v_ctfe_u", "V:U" },
  { "__v_ctfe_w", "V:UU" },
  { "__v_ctfe_f", "V:U" },
  { "__v_ctfe_s", "V:S" },
  { "__v_ctfe_tag", "V:II" },
  { "__v_ctfe_array", "V:aP" },
  { "__v_ctfe_fixed", "V:PIIP" },
  { "__v_ctfe_map", "V:PPP" },
  { "__v_ctfe_fail", "!V:S" },
  { "__v_ctfe_finish", "V:" },
  /* Strings.  */
  { "__v_string_concat", "S:SS" },
  { "__v_string_concat_n", "S:IP" },
  { "__v_string_eq", "B:SS" },
  { "__v_string_cmp", "i:SS" },
  { "__v_string_slice", "S:SII" },
  { "__v_string_slice_gated", "S:SIIii" },
  { "__v_string_from_cstr", "S:c" },
  { "__v_string_from_bytes", "S:PI" },
  { "__v_string_repeat", "S:SI" },
  { "__v_string_to_upper", "S:S" },
  { "__v_string_quote", "S:Si" },
  { "__v_string_bytes", "A:S" },
  { "__v_string_runes", "A:S" },
  { "__v_runes_to_string", "S:A" },
  { "__v_bytes_to_string", "S:A" },
  { "__v_string_hash", "U:S" },
  /* Conversions to strings.  */
  { "__v_i64_str", "S:L" },
  { "__v_fmt_int128", "S:tiiiIi" },
  { "__v_u64_str", "S:U" },
  { "__v_i128_str", "S:T" },
  { "__v_u128_str", "S:t" },
  { "__v_f64_str", "S:F" },
  { "__v_f32_str", "S:f" },
  { "__v_bool_str", "S:B" },
  { "__v_rune_str", "S:u" },
  { "__v_ptr_str", "S:P" },
  { "__v_ptr_hex", "S:P" },
  { "__v_unqualified", "S:S" },
  { "__v_byte_ascii_str", "S:u" },
  /* Formatting for string interpolation.  */
  { "__v_fmt_int", "S:LiiiIi" },
  { "__v_fmt_float", "S:FiIIii" },
  { "__v_fmt_str", "S:SIi" },
  { "__v_fmt_str_cols", "S:SIiI" },
  { "__v_fmt_rune", "S:uIi" },
  /* Arrays.  */
  { "__v_array_new", "A:IIIi" },
  { "__v_array_new_init", "A:IIIPi" },
  { "__v_array_from", "A:IIPi" },
  { "__v_array_push", "V:aPI" },
  { "__v_array_push_many", "V:aPII" },
  { "__v_array_insert", "V:aIPI" },
  { "__v_array_insert_many", "V:aIPII" },
  { "__v_array_delete", "V:aIII" },
  { "__v_array_clear", "V:a" },
  { "__v_array_free", "V:a" },
  { "__v_array_trim", "V:aI" },
  { "__v_array_pop", "V:aPI" },
  { "__v_array_delete_last", "V:aI" },
  { "__v_array_try_push", "B:aPI" },
  { "__v_array_try_insert", "B:aIPI" },
  { "__v_array_pop_left", "V:aPI" },
  { "__v_array_drop", "V:aII" },
  { "__v_array_slice", "A:AIII" },
  { "__v_array_slice_gated", "A:AIIiiI" },
  { "__v_array_clone", "A:AI" },
  { "__v_array_clone_depth", "A:AIIc" },
  { "__v_array_repeat_depth", "A:AIIIc" },
  { "__v_array_reset", "V:aI" },
  { "__v_array_pointers", "A:AI" },
  { "__v_map_free", "V:p" },
  { "__v_print_backtrace", "B:I" },
  { "__v_os_errno", "I:" },
  { "__v_set_errno", "V:I" },
  { "__v_c_stream", "P:I" },
  { "__v_array_reverse", "A:AI" },
  { "__v_array_reverse_in_place", "V:aI" },
  { "__v_array_repeat", "A:AII" },
  { "__v_array_sort", "V:aIP" },
  { "__v_array_sort_ctx", "V:aIPP" },
  { "__v_array_join", "S:AS" },
  { "__v_array_ensure_cap", "V:aII" },
  { "__v_array_eq_bytes", "B:AAI" },
  { "__v_array_index_bytes", "I:API" },
  { "__v_copy", "I:PIPII" },
  { "__v_array_wait", "A:AII" },
  /* Maps.  */
  { "__v_map_new", "P:IIi" },
  { "__v_map_get", "P:PP" },
  { "__v_map_get_or_insert", "P:pPIIi" },
  { "__v_map_set", "V:pPPIIi" },
  { "__v_map_reserve", "V:pIIIi" },
  { "__v_map_try_put", "B:pPPIIi" },
  { "__v_map_delete", "B:PP" },
  { "__v_map_len", "I:P" },
  { "__v_map_keys", "A:P" },
  { "__v_map_values", "A:P" },
  { "__v_map_clone", "P:P" },
  { "__v_map_next", "I:PIpp" },
  { "__v_map_clear", "V:P" },
  { "__v_map_eq", "B:PPP" },
  /* Interfaces and type information.  */
  { "__v_iface_cast", "P:PP" },
  { "__v_iface_convert", "P:PP" },
  { "__v_iface_is", "B:PP" },
  /* Threads, locks and channels.  */
  { "__v_thread_spawn", "P:PP" },
  { "__v_thread_join", "V:P" },
  { "__v_drop_elems", "V:PIIP" },
  { "__v_drop_map", "V:PP" },
  { "__v_drop_iface", "V:P" },
  { "__v_mutex_new", "P:" },
  { "__v_mutex_lock", "V:P" },
  { "__v_mutex_unlock", "V:P" },
  { "__v_mutex_rlock", "V:P" },
  { "__v_mutex_runlock", "V:P" },
  { "__v_mutex_lock_many", "V:IPP" },
  { "__v_mutex_unlock_many", "V:IPP" },
  { "__v_chan_new", "P:II" },
  { "__v_chan_push", "i:PP" },
  { "__v_chan_pop", "i:PP" },
  { "__v_chan_try_push", "i:PP" },
  { "__v_chan_try_pop", "i:PP" },
  { "__v_chan_close", "V:P" },
  { "__v_chan_close_err", "V:PPI" },
  { "__v_chan_err", "P:P" },
  { "__v_chan_len", "I:P" },
  { "__v_chan_cap", "I:P" },
  { "__v_chan_closed", "B:P" },
  { "__v_chan_closed_ref", "!V:" },
  { "__v_chan_select_mode", "I:IPPPLi" },
  /* Arithmetic.  */
  { "__v_ipow", "L:LL" },
  { "__v_upow", "U:UU" },
  { "__v_fpow", "F:FF" },
  { nullptr, nullptr }
};

static std::map<std::string, tree> rt_cache;

tree
v_int_type ()
{
  return gcc_type (bt.int_);
}

static tree
rt_type (char c)
{
  switch (c)
    {
    case 'V': return void_type_node;
    case 'P': return ptr_type_node;
    case 'I': return v_int_type ();
    case 'i': return integer_type_node;
    case 'B': return boolean_type_node;
    case 'S': return gcc_string_type ();
    case 'A': return gcc_array_type ();
    case 'a': return build_pointer_type (gcc_array_type ());
    case 'F': return double_type_node;
    case 'f': return float_type_node;
    case 'L': return gcc_type (bt.i64);
    case 'U': return gcc_type (bt.u64);
    case 'u': return unsigned_type_node;
    case 'c': return build_pointer_type (build_qualified_type
					 (char_type_node, TYPE_QUAL_CONST));
    case 'p': return build_pointer_type (ptr_type_node);
    case 'T': return gcc_type (bt.i128);
    case 't': return gcc_type (bt.u128);
    default: gcc_unreachable ();
    }
}

tree
rt (const char *name)
{
  before_vinit_check_rt (name);
  auto it = rt_cache.find (name);
  if (it != rt_cache.end ())
    return it->second;
  const RtDecl *d = nullptr;
  for (const RtDecl *p = rt_table; p->name; p++)
    if (strcmp (p->name, name) == 0)
      {
	d = p;
	break;
      }
  if (!d)
    {
      internal_error ("unknown V run-time function %qs", name);
      return error_mark_node;
    }
  const char *s = d->sig;
  bool noreturn = false;
  if (*s == '!')
    {
      noreturn = true;
      s++;
    }
  tree ret = rt_type (*s);
  s += 2;	/* Skip the type and the colon.  */
  tree args = NULL_TREE;
  std::vector<tree> ps;
  for (; *s; s++)
    ps.push_back (rt_type (*s));
  for (size_t i = ps.size (); i-- > 0;)
    args = tree_cons (NULL_TREE, ps[i], args);
  tree fntype = build_function_type (ret, chainon (args, void_list_node));
  tree decl = build_fn_decl (name, fntype);
  TREE_PUBLIC (decl) = 1;
  DECL_EXTERNAL (decl) = 1;
  DECL_ARTIFICIAL (decl) = 1;
  /* build_fn_decl makes the function nothrow, but run-time functions can
     panic, and a panic unwinds through V frames, running their defers.  */
  TREE_NOTHROW (decl) = 0;
  if (noreturn)
    {
      TREE_THIS_VOLATILE (decl) = 1;
      TREE_SIDE_EFFECTS (decl) = 1;
    }
  if (strcmp (name, "__v_alloc") == 0 || strcmp (name, "__v_alloc_noscan") == 0)
    DECL_IS_MALLOC (decl) = 1;
  rt_cache[name] = decl;
  return decl;
}

tree
runtime_fn (const char *name)
{
  return rt (name);
}

void
init_runtime_decls ()
{
}

} // namespace vfe
