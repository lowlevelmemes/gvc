/* v.h -- Internal interface of the GNU V run-time library.
   Copyright (C) 2026 Free Software Foundation, Inc.

This file is part of the GNU V run-time library (libv).

Libv is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation; either version 3, or (at your option) any later
version.

Libv is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

Under Section 7 of GPL version 3, you are granted additional
permissions described in the GCC Runtime Library Exception, version
3.1, as published by the Free Software Foundation.

You should have received a copy of the GNU General Public License and
a copy of the GCC Runtime Library Exception along with this program;
see the files COPYING3 and COPYING.RUNTIME respectively.  If not, see
<http://www.gnu.org/licenses/>.  */

/* The data layouts in this file are the ABI between code compiled by the
   V front end (gcc/v) and the run-time library.  They must match the
   types built in gcc/v/v-types.cc, v-gen.cc and v-builtins.cc.

   The core of the run time only uses freestanding headers.  Everything
   that needs an operating system goes through the glue functions
   declared in v-glue.h.

   Defining LIBV_NO_FLOAT leaves out the parts of the run time that use
   floating point, for programs that cannot, such as kernels compiled
   without floating point registers; their V code is compiled with
   -Dnofloat, which leaves out those of the V library.  */

#ifndef LIBV_V_H
#define LIBV_V_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include "v-glue.h"

/* V's int: as wide as a pointer.  */
typedef intptr_t v_int;
typedef uintptr_t v_uint;

typedef struct v_string
{
  uint8_t *str;
  v_int len;
  v_int is_lit;
} v_string;

typedef struct v_array
{
  void *data;
  v_int offset;
  v_int len;
  v_int cap;
  v_int flags;
  v_int element_size;
} v_array;

typedef struct v_iface
{
  void *object;
  const void *itab;
} v_iface;

/* SIG spells the types of the parameters and of the result, or is null in an
   interface where they depend on type parameters.  */
typedef struct v_method_entry
{
  v_string name;
  void *fn;
  const char *sig;
  v_int flags;
  const char *known;
} v_method_entry;

/* The flags of a method: in a type, that its receiver is `mut` or a reference,
   that it is @[unsafe], and that its receiver is `mut`; in an interface, that
   it needs such a receiver, that it may be @[unsafe], and that it may change
   the value.  */
#define V_METHOD_MUT 1
#define V_METHOD_UNSAFE 2
#define V_METHOD_CHANGES 4

typedef struct v_field_entry
{
  v_string name;
  v_int offset;
  const char *sig;
  v_int flags;
  const char *known;
} v_field_entry;

/* KNOWN is null for a public method or field.  For one that its module keeps
   private, it names the modules that that one knows of, each between
   newlines: only the interfaces of those may be implemented by it.  */

/* The flag of a field: that it is mutable, and in an interface, that it has to
   be.  */
#define V_FIELD_MUT 1

typedef struct v_typeinfo
{
  v_string name;
  v_int size;
  v_int nmethods;
  const v_method_entry *methods;
  v_int nfields;
  const v_field_entry *fields;
  v_int is_iface;
  void *str;
  v_string qname;		/* With its module, for messages.  */
  void *eq;			/* bool (*) (void *, void *), or null.  */
  const struct v_typeinfo *base; /* That of what an alias names.  */
  const char *module;		/* Of an interface, its module between
				   newlines, or null where anything may
				   implement it.  */
} v_typeinfo;

#define V_NORETURN __attribute__ ((__noreturn__))
#define V_UNUSED __attribute__ ((__unused__))
#define V_LIKELY(x) __builtin_expect (!!(x), 1)
#define V_UNLIKELY(x) __builtin_expect (!!(x), 0)

/* String literals as V strings.  */
#define V_LIT(s) ((v_string) { (uint8_t *) (s), sizeof (s) - 1, 1 })

/* Memory.  */
void *__v_alloc (v_int size);
void *__v_alloc_noscan (v_int size);
v_int __v_size (v_int n, v_int size);
void __v_chan_closed_ref (void);
bool __v_glue_signal_later (int sig);
void __v_hold_signals (void);
void __v_release_signals (void);
void __v_run_signal_handler (int sig);
void *__v_realloc (void *p, v_int old_size, v_int size);
void __v_free (void *p);
void *__v_memdup (const void *p, v_int size);
void *__v_closure_alloc (v_int size);

/* Closures on processors whose thunks the run time writes itself
   (core.c), as gvc's closure_thunks_p knows: x86-64, and AArch64 but on
   Darwin and Windows, whose static chain register differs.  Elsewhere,
   GCC's trampolines are written into __v_closure_alloc's memory.  */
#if (defined(__x86_64__) && defined(__LP64__)) \
    || (defined(__aarch64__) && defined(__LP64__) && !defined(__APPLE__) \
	&& !defined(_WIN32) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
#define V_CLOSURE_THUNKS 1
void *__v_closure_new (void *fn, void *env);
#endif
void __v_closure_release (void *closure);

/* Makes the memory from LO to HI a root of the garbage collector, which
   then keeps alive what it points to.  */
void __v_gc_add_roots (void *lo, void *hi);

/* Start up.  */
void __v_rt_init (int argc, void *argv, int gc_mode);
void __v_rt_cleanup (void);
v_array __v_arguments (void);
bool __v_print_backtrace (v_int skip);
v_int __v_os_errno (void);
void __v_set_errno (v_int e);
bool __v_issue_compatible (void);
void *__v_c_stream (v_int n);
void __v_drop_map (void *mp, void (*fn) (void *));
void __v_drop_elems (void *p, v_int n, v_int size, void (*fn) (void *));
void __v_drop_iface (void *p);

/* What the builtin module asks of the process and of the garbage
   collector: in hosted.c and glue-memory.c for hosted programs, which
   have them, and in core.c for freestanding ones, which do not.  */
uint64_t __v_getpid (void);
uint64_t __v_gettid (void);
/* Hosted only: the path of the executable, in a buffer of PATH_MAX
   bytes.  */
v_int __v_exe_path (char *buf);
const char *__v_strerror (int errnum);
v_int __v_input_char (void);
int __v_gc_is_enabled (void);
int __v_gc_uses_signal (int sig);
void __v_gc_collect (void);
void __v_gc_set_enabled (int on);
void __v_gc_heap_usage (uint64_t out[5]);
uint64_t __v_gc_memory_use (void);
void *__v_gc_weak_new (void *target);
void *__v_gc_weak_get (void *cell);
void *__v_gc_get_warn_proc (void);
void __v_gc_set_warn_proc (void *cb);
int __v_at_exit (void (*fn) (void));
v_string __v_os_getenv (v_string key, bool *found);
v_int __v_os_access (v_string path, int mode);
v_string __v_os_readlink (v_string path, v_int *err);
v_array __v_read_file_bytes (v_string path, bool *ok);
v_string __v_strftime (v_string fmt, int64_t unix_seconds);
void *__v_alloc_uncollectable (v_int size);
void __v_register_cleanup (void (*fn) (void));
extern int __v_argc;
extern char **__v_argv;
extern int __v_gc_mode;
extern int __v_free_on_growth;

/* Panics and output.  */
void __v_panic (v_string msg) V_NORETURN;
void __v_panic_print (v_string msg);
void __v_panic_at (v_string msg, v_string file, v_int line, v_string fn)
  V_NORETURN;
/* Panic recovery, in panic.c.  */
bool __v_recover (bool unwinding, v_string *msg);
void *__v_panic_current (void);
bool __v_panic_recovered (void);
void __v_panic_end (void *entry);
void __v_panic_resume (void) V_NORETURN;
void __v_panic_cstr (const char *msg) V_NORETURN;
void __v_panic_index (v_int idx, v_int len, int kind) V_NORETURN;
void __v_panic_slice (v_int lo, v_int hi, v_int len) V_NORETURN;
void __v_panic_substr (v_int lo, v_int hi, v_string s) V_NORETURN;
void __v_panic_div0 (void) V_NORETURN;
void __v_panic_mod0 (void) V_NORETURN;
bool __v_iface_nil (const void *p);
v_int __v_iface_type_idx (const void *p);
int __v_str_enter (const void *p);
void __v_str_leave (const void *p);
void __v_panic_as (v_string have, v_string want) V_NORETURN;
void __v_panic_as_iface (const void *itab, v_string want) V_NORETURN;
void __v_panic_none (v_string what) V_NORETURN;
void __v_panic_err (v_string what, v_string err) V_NORETURN;
void __v_exit (int code) V_NORETURN;
void __v_print (v_string s, int fd, int nl);
void __v_write_cstr (int fd, const char *s);
void __v_assert_failed (v_string file, v_int line, v_string fn,
			v_string expr, v_string llabel, v_string left,
			v_string rlabel, v_string right, v_string msg,
			int flags);

/* Strings.  */
v_string __v_string_concat (v_string a, v_string b);
v_string __v_string_concat_n (v_int n, const v_string *parts);
bool __v_string_eq (v_string a, v_string b);
int __v_string_cmp (v_string a, v_string b);
v_string __v_string_slice (v_string s, v_int lo, v_int hi);
v_string __v_string_slice_gated (v_string s, v_int lo, v_int hi, int has_lo,
				 int has_hi);
v_string __v_string_from_cstr (const char *s);
v_string __v_string_from_bytes (const void *p, v_int n);
v_string __v_string_repeat (v_string s, v_int n);
v_string __v_string_to_upper (v_string s);
v_string __v_string_quote (v_string s, int quote);
v_array __v_string_bytes (v_string s);
v_array __v_string_runes (v_string s);
v_string __v_runes_to_string (v_array runes);
v_string __v_bytes_to_string (v_array bytes);
uint64_t __v_string_hash (v_string s);
v_string __v_string_new_len (v_int len);
void __v_string_free (v_string *s);
uint64_t __v_hash_bytes (const void *p, size_t n);

/* UTF-8.  */
int __v_utf8_encode (uint32_t cp, uint8_t *out);
uint32_t __v_utf8_decode (const uint8_t *s, v_int avail, v_int *len);
v_int __v_utf8_char_len (uint8_t c);

/* Conversions.  */
v_string __v_i64_str (int64_t v);
v_string __v_u64_str (uint64_t v);
#ifdef __SIZEOF_INT128__
v_string __v_i128_str (__int128 v);
v_string __v_u128_str (unsigned __int128 v);
#endif
v_string __v_f64_str (double v);
v_string __v_f32_str (float v);
v_string __v_bool_str (bool b);
v_string __v_rune_str (uint32_t r);
v_string __v_ptr_str (const void *p);
v_string __v_ptr_hex (const void *p);
v_string __v_unqualified (v_string name);
v_string __v_byte_ascii_str (uint32_t b);
v_string __v_fmt_int (int64_t v, int is_signed, int base, int upper,
		      v_int width, int flags);
#ifdef __SIZEOF_INT128__
v_string __v_fmt_int128 (unsigned __int128 v, int is_signed, int base,
			 int upper, v_int width, int flags);
#endif
v_string __v_fmt_float (double v, int type, v_int prec, v_int width,
			int flags, int is_f32);
v_string __v_float_sci (double f, v_int n_digit, int is_f32);
v_string __v_float_sci_to_decimal (v_string s);
v_string __v_fmt_str (v_string s, v_int width, int flags);
v_string __v_fmt_str_cols (v_string s, v_int width, int flags, v_int cols);
v_string __v_fmt_rune (uint32_t r, v_int width, int flags);

/* Shortest round trip digits of a double: writes the decimal digits to
   DIGITS (no dot), returns the count, and the decimal exponent such that
   value = 0.d1d2d3... * 10^exp.  */
int __v_dtoa_shortest (double v, int is_f32, char *digits, int *exp10);
/* Exactly rounded digits: N significant digits (mode 'e') or N digits
   after the point (mode 'f').  */
int __v_dtoa_fixed (double v, int mode, int n, char *digits, int *exp10);
double __v_parse_f64 (const char *s, v_int len, bool *ok);

/* Arrays.  */
v_array __v_array_new (v_int len, v_int cap, v_int esize, int noscan);
v_array __v_array_new_init (v_int len, v_int cap, v_int esize,
			    const void *init, int noscan);
v_array __v_array_from (v_int len, v_int esize, const void *data, int noscan);
void __v_array_push (v_array *a, const void *elem, v_int esize);
void __v_array_push_many (v_array *a, const void *src, v_int n,
			  v_int esize);
void __v_array_insert (v_array *a, v_int idx, const void *elem,
		       v_int esize);
void __v_array_insert_many (v_array *a, v_int idx, const void *src,
			    v_int n, v_int esize);
void __v_array_delete (v_array *a, v_int idx, v_int count, v_int esize);
bool __v_array_try_insert (v_array *a, v_int idx, const void *elem,
			   v_int esize);
bool __v_array_try_push (v_array *a, const void *elem, v_int esize);
void __v_array_pop_left (v_array *a, void *out, v_int esize);
void __v_array_drop (v_array *a, v_int n, v_int esize);
void __v_array_clear (v_array *a);
void __v_array_free (v_array *a);
void __v_array_trim (v_array *a, v_int len);
void __v_array_pop (v_array *a, void *out, v_int esize);
void __v_array_delete_last (v_array *a, v_int esize);
v_array __v_array_slice (v_array a, v_int lo, v_int hi, v_int esize);
v_array __v_array_slice_gated (v_array a, v_int lo, v_int hi, int has_lo,
			       int has_hi, v_int esize);
v_array __v_array_clone (v_array a, v_int esize);
v_array __v_array_clone_depth (v_array a, v_int esize, v_int depth,
			       const char *kinds);
v_array __v_array_repeat_depth (v_array a, v_int n, v_int esize,
				v_int depth, const char *kinds);
void __v_array_reset (v_array *a, v_int esize);
v_array __v_array_pointers (v_array a, v_int esize);
v_array __v_array_reverse (v_array a, v_int esize);
void __v_array_reverse_in_place (v_array *a, v_int esize);
v_array __v_array_repeat (v_array a, v_int n, v_int esize);
void __v_array_sort (v_array *a, v_int esize,
		     int (*cmp) (const void *, const void *));
void __v_array_sort_ctx (v_array *a, v_int esize,
			 int (*cmp) (const void *, const void *, void *),
			 void *ctx);
v_string __v_array_join (v_array strs, v_string sep);
void __v_array_ensure_cap (v_array *a, v_int cap, v_int esize);
bool __v_array_eq_bytes (v_array a, v_array b, v_int esize);
v_int __v_array_index_bytes (v_array a, const void *elem, v_int esize);
v_int __v_copy (void *dst, v_int dst_len, const void *src, v_int src_len,
		v_int esize);

/* Maps.  */
void *__v_map_new (v_int key_size, v_int val_size, int key_is_string);
void *__v_map_get (void *m, const void *key);
void *__v_map_get_or_insert (void **mp, const void *key, v_int key_size,
			     v_int val_size, int key_is_string);
void __v_map_set (void **mp, const void *key, const void *val,
		  v_int key_size, v_int val_size, int key_is_string);
bool __v_map_delete (void *m, const void *key);
void __v_map_reserve (void **mp, v_int n, v_int key_size, v_int val_size,
		      int key_is_string);
bool __v_map_try_put (void **mp, const void *key, const void *val,
		      v_int key_size, v_int val_size, int key_is_string);
v_int __v_map_len (void *m);
v_array __v_map_keys (void *m);
v_array __v_map_values (void *m);
void *__v_map_clone (void *m);
void __v_map_free (void **mp);
v_int __v_map_next (void *m, v_int idx, void **key, void **val);
void __v_map_clear (void *m);
bool __v_map_eq (void *a, void *b, bool (*veq) (const void *, const void *));

/* Interfaces.  */
const void *__v_iface_cast (const v_iface *src, const v_typeinfo *target);
const void *__v_iface_convert (const v_iface *src, const v_typeinfo *target);
bool __v_iface_is (const v_iface *src, const v_typeinfo *target);

/* Threads, locks and channels.  */
void *__v_thread_spawn (void (*fn) (void *), void *ctx);
void __v_thread_join (void *th);
void *__v_mutex_new (void);
void __v_mutex_lock (void *m);
void __v_mutex_unlock (void *m);
void __v_mutex_rlock (void *m);
void __v_mutex_runlock (void *m);
void __v_mutex_unlock_any (void *m);
void __v_mutex_lock_many (v_int n, void **mtxs, int *reads);
void __v_mutex_unlock_many (v_int n, void **mtxs, int *reads);
void *__v_chan_new (v_int esize, v_int cap);
int __v_chan_push (void *ch, const void *elem);
int __v_chan_pop (void *ch, void *out);
int __v_chan_try_push (void *ch, const void *elem);
int __v_chan_try_pop (void *ch, void *out);
void __v_chan_close (void *ch);
void __v_chan_close_err (void *ch, const void *err, v_int size);
void *__v_chan_err (void *ch);
v_int __v_chan_len (void *ch);
v_int __v_chan_cap (void *ch);
bool __v_chan_closed (void *ch);
v_int __v_chan_select_mode (v_int n, void **chans, int *is_push,
			    void **ptrs, int64_t timeout_ns, int mode);
uint64_t __v_thread_id (void);
void __v_thread_yield (void);
v_int __v_tls_create (uint64_t *key);
v_int __v_tls_delete (uint64_t key);
v_int __v_tls_set (uint64_t key, void *value);
void *__v_tls_get (uint64_t key);

/* Arithmetic.  */
int64_t __v_ipow (int64_t base, int64_t exp);
uint64_t __v_upow (uint64_t base, uint64_t exp);
double __v_fpow (double base, double exp);

/* Freestanding replacements of a few C library functions.  */
void *__v_memcpy (void *dst, const void *src, size_t n);
void *__v_memmove (void *dst, const void *src, size_t n);
void *__v_memset (void *dst, int c, size_t n);
int __v_memcmp (const void *a, const void *b, size_t n);
size_t __v_strlen (const char *s);

#endif /* LIBV_V_H */
