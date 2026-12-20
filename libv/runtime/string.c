/* string.c -- Strings, UTF-8 and integer formatting of the V run time.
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

#include "v.h"

/* A new string of LEN bytes plus a terminating zero.  */

v_string
__v_string_new_len (v_int len)
{
  v_string s;
  if (V_UNLIKELY (len < 0))
    __v_panic_cstr ("out of memory");
  s.str = (uint8_t *) __v_alloc_noscan ((v_int) ((uint64_t) len + 1));
  s.str[len] = 0;
  s.len = len;
  s.is_lit = 0;
  return s;
}

static const uint8_t empty_cstr[1] = { 0 };

static v_string
empty_string (void)
{
  v_string s = { (uint8_t *) empty_cstr, 0, 1 };
  return s;
}

/* The name of a type, NAME, without the modules in it: `[]Time' for
   `[]time.Time'.  */

v_string
__v_unqualified (v_string name)
{
  v_string r = __v_string_new_len (name.len);
  v_int n = 0, start = 0;
  for (v_int i = 0; i < name.len; i++)
    {
      uint8_t c = name.str[i];
      if (c == '.')
	{
	  n = start;
	  continue;
	}
      r.str[n++] = c;
      if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
	    || (c >= '0' && c <= '9') || c == '_'))
	start = n;
    }
  r.str[n] = 0;
  r.len = n;
  return r;
}

v_string
__v_string_concat (v_string a, v_string b)
{
  if (b.len == 0)
    return a;
  if (a.len == 0)
    return b;
  v_string r = __v_string_new_len (a.len + b.len);
  __builtin_memcpy (r.str, a.str, (size_t) a.len);
  __builtin_memcpy (r.str + a.len, b.str, (size_t) b.len);
  return r;
}

v_string
__v_string_concat_n (v_int n, const v_string *parts)
{
  v_int total = 0;
  for (v_int i = 0; i < n; i++)
    total += parts[i].len;
  if (total == 0)
    return empty_string ();
  v_string r = __v_string_new_len (total);
  v_int pos = 0;
  for (v_int i = 0; i < n; i++)
    {
      if (parts[i].len > 0)
	__builtin_memcpy (r.str + pos, parts[i].str, (size_t) parts[i].len);
      pos += parts[i].len;
    }
  return r;
}

bool
__v_string_eq (v_string a, v_string b)
{
  if (a.len != b.len)
    return false;
  if (a.len == 0 || a.str == b.str)
    return true;
  return __builtin_memcmp (a.str, b.str, (size_t) a.len) == 0;
}

int
__v_string_cmp (v_string a, v_string b)
{
  v_int n = a.len < b.len ? a.len : b.len;
  if (n > 0)
    {
      int c = __builtin_memcmp (a.str, b.str, (size_t) n);
      if (c != 0)
	return c < 0 ? -1 : 1;
    }
  if (a.len == b.len)
    return 0;
  return a.len < b.len ? -1 : 1;
}

/* string.free(): frees a string that is not a literal, and leaves it
   empty.  */

void
__v_string_free (v_string *s)
{
  if (s->is_lit || !s->str)
    return;
  __v_free (s->str);
  s->str = 0;
  s->len = 0;
}

v_string
__v_string_slice (v_string s, v_int lo, v_int hi)
{
  if (V_UNLIKELY (lo < 0 || hi > s.len || lo > hi))
    __v_panic_substr (lo, hi, s);
  if (lo == hi)
    return empty_string ();
  /* Copy, so that the result is zero terminated.  */
  v_string r = __v_string_new_len (hi - lo);
  __builtin_memcpy (r.str, s.str + lo, (size_t) (hi - lo));
  return r;
}

v_string
__v_string_slice_gated (v_string s, v_int lo, v_int hi, int has_lo,
			int has_hi)
{
  if (!has_lo)
    lo = 0;
  if (!has_hi)
    hi = s.len;
  if (lo < 0)
    lo += s.len;
  if (hi < 0)
    hi += s.len;
  if (lo < 0)
    lo = 0;
  if (hi > s.len)
    hi = s.len;
  if (lo >= hi)
    return empty_string ();
  return __v_string_slice (s, lo, hi);
}

v_string
__v_string_from_cstr (const char *s)
{
  if (!s)
    return empty_string ();
  v_string r;
  r.str = (uint8_t *) s;
  r.len = (v_int) __v_strlen (s);
  r.is_lit = 1;
  return r;
}

v_string
__v_string_from_bytes (const void *p, v_int n)
{
  if (n <= 0)
    return empty_string ();
  v_string r = __v_string_new_len (n);
  __builtin_memcpy (r.str, p, (size_t) n);
  return r;
}

v_string
__v_string_repeat (v_string s, v_int n)
{
  if (n <= 0 || s.len == 0)
    return empty_string ();
  if (n == 1)
    return s;
  v_string r = __v_string_new_len (__v_size (n, s.len));
  for (v_int i = 0; i < n; i++)
    __builtin_memcpy (r.str + i * s.len, s.str, (size_t) s.len);
  return r;
}

v_string
__v_string_to_upper (v_string s)
{
  v_string r = __v_string_new_len (s.len);
  for (v_int i = 0; i < s.len; i++)
    {
      uint8_t c = s.str[i];
      r.str[i] = c >= 'a' && c <= 'z' ? c - 32 : c;
    }
  return r;
}

v_string
__v_string_quote (v_string s, int quote)
{
  v_string r = __v_string_new_len (s.len + 2);
  r.str[0] = (uint8_t) quote;
  if (s.len > 0)
    __builtin_memcpy (r.str + 1, s.str, (size_t) s.len);
  r.str[s.len + 1] = (uint8_t) quote;
  return r;
}

v_array
__v_string_bytes (v_string s)
{
  return __v_array_from (s.len, 1, s.str, 1);
}

/* The length of the UTF-8 sequence that byte C starts, the way V's
   library reads it (which counts 0xf8..0xff as starting 4 bytes).  */

v_int
__v_utf8_char_len (uint8_t c)
{
  return ((0xe5000000u >> ((c >> 3) & 0x1e)) & 3) + 1;
}

/* Decode the code point at S.  Like V's library: a byte that does not
   start a valid sequence (a stray continuation byte, a truncated or
   overlong sequence, a surrogate, a value above U+10FFFF) decodes to
   U+FFFD, alone.  */

uint32_t
__v_utf8_decode (const uint8_t *s, v_int avail, v_int *len)
{
  uint8_t c = s[0];
  *len = 1;
  if (c < 0x80)
    return c;
  int n;
  uint32_t cp, min;
  if (c >= 0xc2 && c <= 0xdf)
    n = 2, cp = c & 0x1f, min = 0x80;
  else if (c >= 0xe0 && c <= 0xef)
    n = 3, cp = c & 0x0f, min = 0x800;
  else if (c >= 0xf0 && c <= 0xf4)
    n = 4, cp = c & 0x07, min = 0x10000;
  else
    return 0xfffd;
  if (n > avail)
    return 0xfffd;
  for (int i = 1; i < n; i++)
    {
      if ((s[i] & 0xc0) != 0x80)
	return 0xfffd;
      cp = (cp << 6) | (s[i] & 0x3f);
    }
  if (cp < min || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
    return 0xfffd;
  *len = n;
  return cp;
}

int
__v_utf8_encode (uint32_t cp, uint8_t *out)
{
  /* Surrogates and values above U+10FFFF are not characters.  */
  if (cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
    cp = 0xfffd;
  if (cp < 0x80)
    {
      out[0] = (uint8_t) cp;
      return 1;
    }
  if (cp < 0x800)
    {
      out[0] = (uint8_t) (0xc0 | (cp >> 6));
      out[1] = (uint8_t) (0x80 | (cp & 0x3f));
      return 2;
    }
  if (cp < 0x10000)
    {
      out[0] = (uint8_t) (0xe0 | (cp >> 12));
      out[1] = (uint8_t) (0x80 | ((cp >> 6) & 0x3f));
      out[2] = (uint8_t) (0x80 | (cp & 0x3f));
      return 3;
    }
  out[0] = (uint8_t) (0xf0 | (cp >> 18));
  out[1] = (uint8_t) (0x80 | ((cp >> 12) & 0x3f));
  out[2] = (uint8_t) (0x80 | ((cp >> 6) & 0x3f));
  out[3] = (uint8_t) (0x80 | (cp & 0x3f));
  return 4;
}

v_array
__v_string_runes (v_string s)
{
  v_array a = __v_array_new (0, s.len, 4, 1);
  for (v_int i = 0; i < s.len;)
    {
      v_int n;
      uint32_t cp = __v_utf8_decode (s.str + i, s.len - i, &n);
      __v_array_push (&a, &cp, 4);
      i += n;
    }
  return a;
}

v_string
__v_runes_to_string (v_array runes)
{
  v_int total = 0;
  const uint32_t *r = (const uint32_t *) runes.data;
  uint8_t tmp[4];
  for (v_int i = 0; i < runes.len; i++)
    total += __v_utf8_encode (r[i], tmp);
  v_string s = __v_string_new_len (total);
  v_int pos = 0;
  for (v_int i = 0; i < runes.len; i++)
    pos += __v_utf8_encode (r[i], s.str + pos);
  return s;
}

v_string
__v_bytes_to_string (v_array bytes)
{
  return __v_string_from_bytes (bytes.data, bytes.len);
}

uint64_t
__v_hash_bytes (const void *p, size_t n)
{
  /* FNV-1a with a final mix.  */
  const uint8_t *b = (const uint8_t *) p;
  uint64_t h = 0xcbf29ce484222325ULL;
  for (size_t i = 0; i < n; i++)
    {
      h ^= b[i];
      h *= 0x100000001b3ULL;
    }
  h ^= h >> 33;
  h *= 0xff51afd7ed558ccdULL;
  h ^= h >> 33;
  return h;
}

uint64_t
__v_string_hash (v_string s)
{
  return __v_hash_bytes (s.str, (size_t) s.len);
}

/* ------------------------------------------------------------------
   Integers to strings.  */

static v_string
from_buf (const char *p, v_int n)
{
  v_string s = __v_string_new_len (n);
  __builtin_memcpy (s.str, p, (size_t) n);
  return s;
}

static int
u64_digits (uint64_t v, char *end)
{
  char *p = end;
  do
    {
      *--p = (char) ('0' + v % 10);
      v /= 10;
    }
  while (v);
  return (int) (end - p);
}

v_string
__v_u64_str (uint64_t v)
{
  char buf[24];
  int n = u64_digits (v, buf + sizeof buf);
  return from_buf (buf + sizeof buf - n, n);
}

v_string
__v_i64_str (int64_t v)
{
  char buf[24];
  uint64_t u = v < 0 ? (uint64_t) 0 - (uint64_t) v : (uint64_t) v;
  int n = u64_digits (u, buf + sizeof buf);
  if (v < 0)
    buf[sizeof buf - ++n] = '-';
  return from_buf (buf + sizeof buf - n, n);
}

#ifdef __SIZEOF_INT128__
v_string
__v_u128_str (unsigned __int128 v)
{
  char buf[48];
  char *p = buf + sizeof buf;
  do
    {
      *--p = (char) ('0' + (int) (v % 10));
      v /= 10;
    }
  while (v);
  return from_buf (p, buf + sizeof buf - p);
}

v_string
__v_i128_str (__int128 v)
{
  if (v >= 0)
    return __v_u128_str ((unsigned __int128) v);
  v_string s = __v_u128_str ((unsigned __int128) 0 - (unsigned __int128) v);
  v_string m = { (uint8_t *) "-", 1, 1 };
  return __v_string_concat (m, s);
}
#endif

v_string
__v_bool_str (bool b)
{
  return b ? V_LIT ("true") : V_LIT ("false");
}

v_string
__v_rune_str (uint32_t r)
{
  uint8_t buf[4];
  int n = __v_utf8_encode (r, buf);
  return from_buf ((const char *) buf, n);
}

v_string
__v_byte_ascii_str (uint32_t b)
{
  char c = (char) b;
  return from_buf (&c, 1);
}

v_string
__v_ptr_str (const void *p)
{
  return __v_fmt_int ((int64_t) (uintptr_t) p, 0, 16, 0, 0, 8);
}

/* The address P in hexadecimal without 0x, as V prints references to
   scalars, and pointers inside other values.  */
v_string
__v_ptr_hex (const void *p)
{
  return __v_fmt_int ((int64_t) (uintptr_t) p, 0, 16, 0, 0, 0);
}

/* FLAGS: 1 left align, 2 zero pad, 4 always show the sign, 8 0x prefix,
   16 left align with zeros after the number.  */

static v_string
pad (const char *body, v_int len, v_int width, int flags, int sign_len)
{
  if (width <= len)
    return from_buf (body, len);
  v_string s = __v_string_new_len (width);
  v_int fill = width - len;
  if (flags & 1)
    {
      __builtin_memcpy (s.str, body, (size_t) len);
      __builtin_memset (s.str + len, (flags & 16) ? '0' : ' ', (size_t) fill);
    }
  else if (flags & 2)
    {
      __builtin_memcpy (s.str, body, (size_t) sign_len);
      __builtin_memset (s.str + sign_len, '0', (size_t) fill);
      __builtin_memcpy (s.str + sign_len + fill, body + sign_len,
			(size_t) (len - sign_len));
    }
  else
    {
      __builtin_memset (s.str, ' ', (size_t) fill);
      __builtin_memcpy (s.str + fill, body, (size_t) len);
    }
  return s;
}

v_string
__v_fmt_int (int64_t v, int is_signed, int base, int upper, v_int width,
	     int flags)
{
  char buf[80];
  char *end = buf + sizeof buf;
  char *p = end;
  bool neg = is_signed && v < 0;
  uint64_t u = neg ? (uint64_t) 0 - (uint64_t) v : (uint64_t) v;
  const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  do
    {
      *--p = digits[u % (unsigned) base];
      u /= (unsigned) base;
    }
  while (u);
  if (flags & 8)
    {
      *--p = 'x';
      *--p = '0';
    }
  int sign_len = 0;
  if (neg)
    {
      *--p = '-';
      sign_len = 1;
    }
  else if ((flags & 4) && base == 10)
    {
      *--p = '+';
      sign_len = 1;
    }
  /* As with the official compiler, a decimal number aligned left with
     zero padding and no sign flag is followed by zeros.  */
  if (base == 10 && (flags & 3) == 3 && !(flags & 4))
    flags |= 16;
  return pad (p, end - p, width, flags, sign_len);
}

#ifdef __SIZEOF_INT128__
/* __v_fmt_int for 128-bit integers.  */

v_string
__v_fmt_int128 (unsigned __int128 v, int is_signed, int base, int upper,
		v_int width, int flags)
{
  char buf[160];
  char *end = buf + sizeof buf;
  char *p = end;
  bool neg = is_signed && (__int128) v < 0;
  unsigned __int128 u = neg ? (unsigned __int128) 0 - v : v;
  const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  do
    {
      *--p = digits[(int) (u % (unsigned) base)];
      u /= (unsigned) base;
    }
  while (u);
  if (flags & 8)
    {
      *--p = 'x';
      *--p = '0';
    }
  int sign_len = 0;
  if (neg)
    {
      *--p = '-';
      sign_len = 1;
    }
  else if ((flags & 4) && base == 10)
    {
      *--p = '+';
      sign_len = 1;
    }
  /* As with the official compiler, a decimal number aligned left with
     zero padding and no sign flag is followed by zeros.  */
  if (base == 10 && (flags & 3) == 3 && !(flags & 4))
    flags |= 16;
  return pad (p, end - p, width, flags, sign_len);
}
#endif

v_string
__v_fmt_str (v_string s, v_int width, int flags)
{
  /* Width counts characters, not bytes.  */
  v_int chars = 0;
  for (v_int i = 0; i < s.len; i += __v_utf8_char_len (s.str[i]))
    chars++;
  return __v_fmt_str_cols (s, width, flags, chars);
}

/* S padded to WIDTH columns, as FLAGS say, where S takes COLS of them.  */

v_string
__v_fmt_str_cols (v_string s, v_int width, int flags, v_int cols)
{
  v_int chars = cols;
  if (width <= chars)
    return s;
  v_int fill = width - chars;
  v_string r = __v_string_new_len (s.len + fill);
  if (flags & 1)
    {
      /* With zero padding too, zeros, as with the official compiler.  */
      __builtin_memcpy (r.str, s.str, (size_t) s.len);
      __builtin_memset (r.str + s.len, (flags & 2) && !(flags & 4) ? '0' : ' ',
			(size_t) fill);
    }
  else
    {
      __builtin_memset (r.str, (flags & 2) ? '0' : ' ', (size_t) fill);
      __builtin_memcpy (r.str + fill, s.str, (size_t) s.len);
    }
  return r;
}

v_string
__v_fmt_rune (uint32_t r, v_int width, int flags)
{
  return __v_fmt_str (__v_rune_str (r), width, flags);
}
