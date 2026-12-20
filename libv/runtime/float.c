/* float.c -- Exact conversions between floating point numbers and
   decimal text for the V run time, without the C library.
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

/* Shortest digits are generated with the free-format algorithm of
   Steele & White / Burger & Dybvig; fixed precision output and parsing
   are done exactly with big integers and round half to even.  */

#include "v.h"

#ifndef LIBV_NO_FLOAT

#define BN_WORDS 140

typedef struct
{
  int n;
  uint32_t w[BN_WORDS];
} bn;

static void
bn_set_u64 (bn *a, uint64_t v)
{
  a->n = 0;
  while (v)
    {
      a->w[a->n++] = (uint32_t) v;
      v >>= 32;
    }
}

static void
bn_copy (bn *d, const bn *s)
{
  d->n = s->n;
  for (int i = 0; i < s->n; i++)
    d->w[i] = s->w[i];
}

static int
bn_is_zero (const bn *a)
{
  return a->n == 0;
}

static void
bn_trim (bn *a)
{
  while (a->n > 0 && a->w[a->n - 1] == 0)
    a->n--;
}

static void
bn_mul_small (bn *a, uint32_t m)
{
  uint64_t carry = 0;
  for (int i = 0; i < a->n; i++)
    {
      uint64_t p = (uint64_t) a->w[i] * m + carry;
      a->w[i] = (uint32_t) p;
      carry = p >> 32;
    }
  if (carry && a->n < BN_WORDS)
    a->w[a->n++] = (uint32_t) carry;
}

static void
bn_add_small (bn *a, uint32_t v)
{
  uint64_t carry = v;
  for (int i = 0; i < a->n && carry; i++)
    {
      uint64_t s = (uint64_t) a->w[i] + carry;
      a->w[i] = (uint32_t) s;
      carry = s >> 32;
    }
  if (carry && a->n < BN_WORDS)
    a->w[a->n++] = (uint32_t) carry;
}

static void
bn_mul_pow10 (bn *a, int k)
{
  while (k >= 9)
    {
      bn_mul_small (a, 1000000000u);
      k -= 9;
    }
  static const uint32_t p10[] = { 1, 10, 100, 1000, 10000, 100000, 1000000,
				  10000000, 100000000 };
  if (k > 0)
    bn_mul_small (a, p10[k]);
}

static void
bn_shl (bn *a, int bits)
{
  if (bn_is_zero (a) || bits <= 0)
    return;
  int words = bits / 32, b = bits % 32;
  int n = a->n + words + 1;
  if (n > BN_WORDS)
    n = BN_WORDS;
  for (int i = n - 1; i >= 0; i--)
    {
      int src = i - words;
      uint32_t hi = src >= 0 && src < a->n ? a->w[src] : 0;
      uint32_t lo = src - 1 >= 0 && src - 1 < a->n ? a->w[src - 1] : 0;
      a->w[i] = b ? (hi << b) | (lo >> (32 - b)) : hi;
    }
  a->n = n;
  bn_trim (a);
}

static int
bn_cmp (const bn *a, const bn *b)
{
  if (a->n != b->n)
    return a->n < b->n ? -1 : 1;
  for (int i = a->n - 1; i >= 0; i--)
    if (a->w[i] != b->w[i])
      return a->w[i] < b->w[i] ? -1 : 1;
  return 0;
}

/* a -= b, requires a >= b.  */

static void
bn_sub (bn *a, const bn *b)
{
  int64_t borrow = 0;
  for (int i = 0; i < a->n; i++)
    {
      int64_t d = (int64_t) a->w[i] - (i < b->n ? b->w[i] : 0) - borrow;
      borrow = d < 0;
      a->w[i] = (uint32_t) (d + (borrow ? ((int64_t) 1 << 32) : 0));
    }
  bn_trim (a);
}

static void
bn_add (bn *a, const bn *b)
{
  uint64_t carry = 0;
  int n = a->n > b->n ? a->n : b->n;
  for (int i = 0; i < n; i++)
    {
      uint64_t s = (uint64_t) (i < a->n ? a->w[i] : 0)
		   + (i < b->n ? b->w[i] : 0) + carry;
      a->w[i] = (uint32_t) s;
      carry = s >> 32;
    }
  a->n = n;
  if (carry && a->n < BN_WORDS)
    a->w[a->n++] = (uint32_t) carry;
}

static int
bn_bitlen (const bn *a)
{
  if (a->n == 0)
    return 0;
  return (a->n - 1) * 32 + (32 - __builtin_clz (a->w[a->n - 1]));
}

static int
bn_bit (const bn *a, int i)
{
  int w = i / 32;
  if (w >= a->n)
    return 0;
  return (a->w[w] >> (i % 32)) & 1;
}

/* q = a / b, r = a % b by shift and subtract.  */

static void
bn_divmod (const bn *a, const bn *b, bn *q, bn *r)
{
  q->n = 0;
  r->n = 0;
  int len = bn_bitlen (a);
  int qwords = (len + 31) / 32;
  for (int i = 0; i < qwords; i++)
    q->w[i] = 0;
  q->n = qwords;
  for (int i = len - 1; i >= 0; i--)
    {
      bn_shl (r, 1);
      if (bn_bit (a, i))
	{
	  if (r->n == 0)
	    {
	      r->n = 1;
	      r->w[0] = 1;
	    }
	  else
	    r->w[0] |= 1;
	}
      if (bn_cmp (r, b) >= 0)
	{
	  bn_sub (r, b);
	  q->w[i / 32] |= 1u << (i % 32);
	}
    }
  bn_trim (q);
}

/* Digit by repeated subtraction: returns floor(a / b) (< 10), a %= b.  */

static int
bn_digit (bn *a, const bn *b)
{
  int d = 0;
  while (bn_cmp (a, b) >= 0)
    {
      bn_sub (a, b);
      d++;
    }
  return d;
}

/* Decimal digits of a big integer.  */

static int
bn_to_decimal (const bn *a, char *out)
{
  bn t;
  bn_copy (&t, a);
  char tmp[1400];
  int n = 0;
  if (bn_is_zero (&t))
    {
      out[0] = '0';
      return 1;
    }
  while (!bn_is_zero (&t))
    {
      uint64_t rem = 0;
      for (int i = t.n - 1; i >= 0; i--)
	{
	  uint64_t cur = (rem << 32) | t.w[i];
	  t.w[i] = (uint32_t) (cur / 1000000000u);
	  rem = cur % 1000000000u;
	}
      bn_trim (&t);
      for (int k = 0; k < 9; k++)
	{
	  tmp[n++] = (char) ('0' + rem % 10);
	  rem /= 10;
	  if (bn_is_zero (&t) && rem == 0)
	    break;
	}
    }
  while (n > 1 && tmp[n - 1] == '0')
    n--;
  for (int i = 0; i < n; i++)
    out[i] = tmp[n - 1 - i];
  return n;
}

typedef union
{
  double d;
  uint64_t u;
} f64u;

typedef union
{
  float f;
  uint32_t u;
} f32u;

/* Decompose a finite positive value into f * 2^e.  */

static void
decompose (double v, int is_f32, uint64_t *f, int *e, int *min_e,
	   int *mant_bits)
{
  if (is_f32)
    {
      f32u x;
      x.f = (float) v;
      int be = (int) ((x.u >> 23) & 0xff);
      uint64_t m = x.u & 0x7fffff;
      *mant_bits = 23;
      *min_e = -149;
      if (be == 0)
	{
	  *f = m;
	  *e = -149;
	}
      else
	{
	  *f = m | (1u << 23);
	  *e = be - 150;
	}
      return;
    }
  f64u x;
  x.d = v;
  int be = (int) ((x.u >> 52) & 0x7ff);
  uint64_t m = x.u & 0xfffffffffffffULL;
  *mant_bits = 52;
  *min_e = -1074;
  if (be == 0)
    {
      *f = m;
      *e = -1074;
    }
  else
    {
      *f = m | (1ULL << 52);
      *e = be - 1075;
    }
}

int
__v_dtoa_shortest (double v, int is_f32, char *digits, int *exp10)
{
  if (v < 0)
    v = -v;
  if (v == 0)
    {
      digits[0] = '0';
      *exp10 = 1;
      return 1;
    }
  uint64_t f;
  int e, min_e, mant_bits;
  decompose (v, is_f32, &f, &e, &min_e, &mant_bits);
  bool even = (f & 1) == 0;
  bn r, s, mp, mm;
  bool unequal = f == (1ULL << mant_bits) && e > min_e;
  if (e >= 0)
    {
      bn_set_u64 (&r, f);
      bn_shl (&r, e);
      bn_set_u64 (&mm, 1);
      bn_shl (&mm, e);
      if (unequal)
	{
	  bn_shl (&r, 2);
	  bn_set_u64 (&s, 4);
	  bn_copy (&mp, &mm);
	  bn_shl (&mp, 1);
	}
      else
	{
	  bn_shl (&r, 1);
	  bn_set_u64 (&s, 2);
	  bn_copy (&mp, &mm);
	}
    }
  else
    {
      bn_set_u64 (&r, f);
      if (unequal)
	{
	  bn_shl (&r, 2);
	  bn_set_u64 (&s, 1);
	  bn_shl (&s, 2 - e);
	  bn_set_u64 (&mp, 2);
	  bn_set_u64 (&mm, 1);
	}
      else
	{
	  bn_shl (&r, 1);
	  bn_set_u64 (&s, 1);
	  bn_shl (&s, 1 - e);
	  bn_set_u64 (&mp, 1);
	  bn_set_u64 (&mm, 1);
	}
    }
  /* Estimate k = ceil(log10 v).  */
  int bits = 64 - __builtin_clzll (f) + e;
  double kt = (bits - 1) * 0.30102999566398119521 - 1e-10;
  int k = (int) kt;
  if ((double) k < kt)
    k++;
  if (k >= 0)
    {
      bn_mul_pow10 (&s, k);
    }
  else
    {
      bn_mul_pow10 (&r, -k);
      bn_mul_pow10 (&mp, -k);
      bn_mul_pow10 (&mm, -k);
    }
  /* Fix up the estimate.  */
  for (;;)
    {
      bn t;
      bn_copy (&t, &r);
      bn_add (&t, &mp);
      int c = bn_cmp (&t, &s);
      if (even ? c >= 0 : c > 0)
	{
	  bn_mul_small (&s, 10);
	  k++;
	}
      else
	break;
    }
  int n = 0;
  for (;;)
    {
      bn_mul_small (&r, 10);
      bn_mul_small (&mp, 10);
      bn_mul_small (&mm, 10);
      int d = bn_digit (&r, &s);
      bn t;
      bn_copy (&t, &r);
      bn_add (&t, &mp);
      int c1 = bn_cmp (&r, &mm);
      int c2 = bn_cmp (&t, &s);
      bool tc1 = even ? c1 <= 0 : c1 < 0;
      bool tc2 = even ? c2 >= 0 : c2 > 0;
      if (!tc1 && !tc2)
	{
	  digits[n++] = (char) ('0' + d);
	  continue;
	}
      if (tc1 && !tc2)
	digits[n++] = (char) ('0' + d);
      else if (!tc1 && tc2)
	digits[n++] = (char) ('0' + d + 1);
      else
	{
	  /* Both: pick the closer, 2r < s rounds down.  */
	  bn t2;
	  bn_copy (&t2, &r);
	  bn_shl (&t2, 1);
	  int c = bn_cmp (&t2, &s);
	  digits[n++] = (char) ('0' + (c < 0 || (c == 0 && (d & 1) == 0)
				       ? d : d + 1));
	}
      break;
    }
  *exp10 = k;
  return n;
}

/* Exact rounding: MODE 'f' gives N digits after the point, MODE 'e' N
   significant digits.  Returns the digit count; *EXP10 is the position
   of the decimal point (value = 0.digits * 10^exp10).  */

int
__v_dtoa_fixed (double v, int mode, int n, char *digits, int *exp10)
{
  if (v < 0)
    v = -v;
  if (n > 1101)
    n = 1101;
  uint64_t f;
  int e, min_e, mant_bits;
  decompose (v, 0, &f, &e, &min_e, &mant_bits);
  /* No double has more than 767 significant digits, and one that is a
     multiple of a power of two has no decimals: the digits after those are
     ZEROS zeros.  */
  int zeros = 0;
  if (f != 0 && mode == 'e' && n > 780)
    {
      zeros = n - 780;
      n = 780;
    }
  else if (f != 0 && mode == 'f' && e >= 0)
    {
      zeros = n;
      n = 0;
    }
  if (f == 0)
    {
      int cnt = mode == 'f' ? (n > 0 ? n : 1) : (n > 0 ? n : 1);
      for (int i = 0; i < cnt; i++)
	digits[i] = '0';
      *exp10 = mode == 'f' ? 1 : 1;
      if (mode == 'f')
	{
	  digits[0] = '0';
	  for (int i = 1; i <= n; i++)
	    digits[i] = '0';
	  *exp10 = 1;
	  return n + 1;
	}
      return cnt;
    }
  int scale;	/* Power of ten to multiply by before rounding.  */
  if (mode == 'f')
    scale = n;
  else
    {
      int bits = 64 - __builtin_clzll (f) + e;
      double xt = (bits - 1) * 0.30102999566398119521;
      int x = (int) xt;
      if ((double) x > xt)
	x--;
      if (n < 1)
	n = 1;
      scale = n - 1 - x;
    }
  for (int attempt = 0; attempt < 3; attempt++)
    {
      /* R = round(f * 2^e * 10^scale).  */
      bn num, den, q, rem;
      bn_set_u64 (&num, f);
      bn_set_u64 (&den, 1);
      if (e >= 0)
	bn_shl (&num, e);
      else
	bn_shl (&den, -e);
      if (scale >= 0)
	bn_mul_pow10 (&num, scale);
      else
	bn_mul_pow10 (&den, -scale);
      bn_divmod (&num, &den, &q, &rem);
      bn_shl (&rem, 1);
      int c = bn_cmp (&rem, &den);
      if (c > 0 || (c == 0 && (q.n > 0 && (q.w[0] & 1))))
	bn_add_small (&q, 1);
      int len = bn_to_decimal (&q, digits);
      if (mode == 'e')
	{
	  if (len > n)
	    {
	      scale--;
	      continue;
	    }
	  if (len < n)
	    {
	      scale++;
	      continue;
	    }
	  *exp10 = len - scale;
	  for (int i = 0; i < zeros; i++)
	    digits[len++] = '0';
	  return len;
	}
      /* Fixed: pad so that there is at least one integer digit.  */
      if (len <= n)
	{
	  int pad = n + 1 - len;
	  for (int i = len - 1; i >= 0; i--)
	    digits[i + pad] = digits[i];
	  for (int i = 0; i < pad; i++)
	    digits[i] = '0';
	  len += pad;
	}
      *exp10 = len - n;
      for (int i = 0; i < zeros; i++)
	digits[len++] = '0';
      return len;
    }
  *exp10 = 0;
  digits[0] = '0';
  return 1;
}

/* ------------------------------------------------------------------
   V's float to string.  */

static v_string
mk (const char *p, v_int n)
{
  v_string s = __v_string_new_len (n);
  __builtin_memcpy (s.str, p, (size_t) n);
  return s;
}

static int
put_exp (char *p, int x)
{
  int i = 0;
  p[i++] = 'e';
  if (x < 0)
    {
      p[i++] = '-';
      x = -x;
    }
  else
    p[i++] = '+';
  if (x < 10)
    p[i++] = '0';
  char t[8];
  int n = 0;
  do
    {
      t[n++] = (char) ('0' + x % 10);
      x /= 10;
    }
  while (x);
  while (n)
    p[i++] = t[--n];
  return i;
}

static v_string
float_str (double v, int is_f32)
{
  f64u u;
  u.d = v;
  bool neg = (u.u >> 63) != 0;
  if (v != v)
    return V_LIT ("nan");
  if (v == __builtin_inf ())
    return V_LIT ("+inf");
  if (v == -__builtin_inf ())
    return V_LIT ("-inf");
  if (v == 0)
    return neg ? V_LIT ("-0.0") : V_LIT ("0.0");
  char d[40];
  int k;
  int n = __v_dtoa_shortest (v, is_f32, d, &k);
  char out[80];
  int i = 0;
  if (neg)
    out[i++] = '-';
  double a = neg ? -v : v;
  if (a >= 0.0001 && a < 1.0e6)
    {
      if (k <= 0)
	{
	  out[i++] = '0';
	  out[i++] = '.';
	  for (int z = 0; z < -k; z++)
	    out[i++] = '0';
	  for (int z = 0; z < n; z++)
	    out[i++] = d[z];
	}
      else if (k >= n)
	{
	  for (int z = 0; z < n; z++)
	    out[i++] = d[z];
	  for (int z = n; z < k; z++)
	    out[i++] = '0';
	  out[i++] = '.';
	  out[i++] = '0';
	}
      else
	{
	  for (int z = 0; z < k; z++)
	    out[i++] = d[z];
	  out[i++] = '.';
	  for (int z = k; z < n; z++)
	    out[i++] = d[z];
	}
      return mk (out, i);
    }
  out[i++] = d[0];
  if (n > 1)
    {
      out[i++] = '.';
      for (int z = 1; z < n; z++)
	out[i++] = d[z];
    }
  i += put_exp (out + i, k - 1);
  return mk (out, i);
}

v_string
__v_f64_str (double v)
{
  return float_str (v, 0);
}

v_string
__v_f32_str (float v)
{
  return float_str ((double) v, 1);
}

/* Fixed notation of A (positive or zero) with PREC decimals, the way V's
   C backend writes it: the digits are those of the shortest
   representation, padded with zeros; where they do not fit, those of the
   shortest representation of A plus half a unit of the last decimal, cut
   there.  Returns the length written to OUT.  */

static int
fixed_digits (double a, int is_f32, int prec, char *out)
{
  int len = 0;
  char sd[40];
  int sk;
  int sn = __v_dtoa_shortest (a, is_f32, sd, &sk);
  if (a == 0)
    {
      sn = 1;
      sd[0] = '0';
      sk = 1;
    }
  if (prec < sn - sk)
    {
      /* 5e-(PREC + 1), as V's 0.5 * pow (10.0, -PREC), at most 35.  */
      char r[8];
      int rl = 0;
      int cp = (prec > 35 ? 35 : prec) + 1;
      r[rl++] = '5';
      r[rl++] = 'e';
      r[rl++] = '-';
      if (cp >= 10)
	r[rl++] = (char) ('0' + cp / 10);
      r[rl++] = (char) ('0' + cp % 10);
      bool ok;
      sn = __v_dtoa_shortest (a + __v_parse_f64 (r, rl, &ok), 0, sd, &sk);
    }
  if (sk <= 0)
    out[len++] = '0';
  else
    for (int z = 0; z < sk; z++)
      out[len++] = z < sn ? sd[z] : '0';
  if (prec > 0)
    {
      out[len++] = '.';
      for (int z = 0; z < prec; z++)
	{
	  int idx = sk + z;
	  out[len++] = idx >= 0 && idx < sn ? sd[idx] : '0';
	}
    }
  return len;
}

static int
strip_zeros (char *buf, int start, int i)
{
  int dot = -1;
  for (int z = start; z < i; z++)
    if (buf[z] == '.')
      dot = z;
  if (dot < 0)
    return i;
  while (i > dot + 1 && buf[i - 1] == '0')
    i--;
  if (i == dot + 1)
    i = dot;
  return i;
}

static v_string
pad (const char *buf, v_int i, int sign_len, v_int width, int flags)
{
  if (width <= i)
    return mk (buf, i);
  v_string s = __v_string_new_len (width);
  v_int fill = width - i;
  if (flags & 1)
    {
      __builtin_memcpy (s.str, buf, (size_t) i);
      __builtin_memset (s.str + i, (flags & 16) ? '0' : ' ', (size_t) fill);
    }
  else if (flags & 2)
    {
      __builtin_memcpy (s.str, buf, (size_t) sign_len);
      __builtin_memset (s.str + sign_len, '0', (size_t) fill);
      __builtin_memcpy (s.str + sign_len + fill, buf + sign_len,
			(size_t) (i - sign_len));
    }
  else
    {
      __builtin_memset (s.str, ' ', (size_t) fill);
      __builtin_memcpy (s.str + fill, buf, (size_t) i);
    }
  return s;
}

/* The decimals that are computed: no double has a nonzero digit after the
   1074th.  The buffers below hold them, and the 309 digits before them.  */

#define MAX_PREC 1100

/* Float interpolation: `${v:[flags][width][.prec][type]}'.  TYPE is 0
   when none is given, PREC is negative when none is given.  FLAGS: 1
   left, 2 zero pad, 4 plus.  Following V's C backend: without a
   precision, every type writes the shortest representation; `+' needs a
   width or a precision; infinities have a sign.  Following V's
   documentation where the C backend differs: the `0' flag pads with
   zeros, and an upper-case type writes upper-case letters.  */

v_string
__v_fmt_float (double v, int type, v_int prec, v_int width, int flags,
	       int is_f32)
{
  f64u u;
  u.d = v;
  bool neg = (u.u >> 63) != 0;
  bool upper = type == 'F' || type == 'E' || type == 'G';
  bool nan = v != v;
  bool inf = !nan && (v == __builtin_inf () || v == -__builtin_inf ());
  char buf[1600];
  int i = 0;
  int sign_len = 0;
  if (prec < 0 && width <= 0)
    {
      v_string s = float_str (v, is_f32);
      if (upper)
	s = __v_string_to_upper (s);
      return s;
    }
  if (nan)
    neg = false;
  /* The C backend writes `+inf', except with an explicit e or g.  */
  bool eg = prec >= 0 && (type == 'e' || type == 'E' || type == 'g'
			  || type == 'G');
  if (neg)
    buf[i++] = '-', sign_len = 1;
  else if ((flags & 4) || (inf && !eg))
    buf[i++] = '+', sign_len = 1;
  double a = neg ? -v : v;
  if (nan || inf)
    {
      const char *t = nan ? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
      for (int z = 0; t[z]; z++)
	buf[i++] = t[z];
      return pad (buf, i, sign_len, width, flags & ~2);
    }
  if (prec < 0)
    {
      /* A width alone: the shortest representation.  */
      v_string s = float_str (a, is_f32);
      for (int z = 0; z < s.len && i < 1500; z++)
	buf[i++] = (char) s.str[z];
      if (upper)
	for (int z = 0; z < i; z++)
	  if (buf[z] == 'e')
	    buf[z] = 'E';
      /* Aligned left with zero padding and no sign flag: followed by
	 zeros, as with the official compiler.  */
      if ((flags & 3) == 3 && !(flags & 4))
	flags |= 16;
      return pad (buf, i, sign_len, width, flags);
    }
  int t = type;
  bool strip = false;
  bool exact = false;
  /* The decimals after those are ZEROS zeros, which go before the place
     TAIL of BUF.  */
  v_int zeros = 0;
  int tail = -1;
  if (prec > MAX_PREC)
    {
      zeros = prec - MAX_PREC;
      prec = MAX_PREC;
    }
  if (t == 0)
    {
      /* Like `g': fixed notation for 1e-5 <= |v| < 999999, otherwise
	 an exponent with PREC - 1 decimals; no trailing zeros.  */
      strip = true;
      if (a == 0 || (a >= 0.00001 && a < 999999.0))
	t = 'f';
      else
	{
	  t = 'e';
	  prec = prec > 0 ? prec - 1 : 0;
	}
    }
  else if (t == 'g' || t == 'G')
    {
      /* C's %g.  */
      char d[1600];
      int k;
      int p = prec == 0 ? 1 : (int) prec;
      int x = 0;
      if (a != 0)
	{
	  __v_dtoa_fixed (a, 'e', p, d, &k);
	  x = k - 1;
	}
      if (p > x && x >= -4)
	{
	  t = 'f';
	  prec = p - 1 - x;
	}
      else
	{
	  t = 'e';
	  prec = p - 1;
	}
      strip = true;
      exact = true;
    }
  if ((t == 'f' || t == 'F') && exact)
    {
      /* The exact digits, as C's %g writes them.  */
      char d[1600];
      int k;
      int n = __v_dtoa_fixed (a, 'f', (int) prec, d, &k);
      int start = i;
      for (int z = 0; z < k; z++)
	buf[i++] = d[z];
      if (prec > 0)
	{
	  buf[i++] = '.';
	  for (int z = k; z < n; z++)
	    buf[i++] = d[z];
	}
      i = strip_zeros (buf, start, i);
    }
  else if (t == 'f' || t == 'F')
    {
      int start = i;
      /* Single precision values are written with the digits of their
	 double value.  */
      i += fixed_digits (a, 0, (int) prec, buf + i);
      if (strip)
	i = strip_zeros (buf, start, i);
      else
	tail = i;
    }
  else
    {
      char d[1600];
      int k;
      int n = __v_dtoa_fixed (a, 'e', (int) prec + 1, d, &k);
      if (a == 0)
	k = 1;
      int start = i;
      buf[i++] = d[0];
      if (prec > 0)
	{
	  buf[i++] = '.';
	  for (int z = 1; z < n; z++)
	    buf[i++] = d[z];
	  if (strip)
	    i = strip_zeros (buf, start, i);
	  else
	    tail = i;
	}
      i += put_exp (buf + i, k - 1);
      if (upper)
	for (int z = 0; z < i; z++)
	  if (buf[z] == 'e')
	    buf[z] = 'E';
    }
  if (zeros > 0 && tail >= 0)
    {
      v_int len;
      if (__builtin_add_overflow (zeros, (v_int) i, &len))
	__v_panic_cstr ("out of memory");
      v_string s = __v_string_new_len (len);
      __builtin_memcpy (s.str, buf, (size_t) tail);
      __builtin_memset (s.str + tail, '0', (size_t) zeros);
      __builtin_memcpy (s.str + tail + zeros, buf + tail, (size_t) (i - tail));
      return pad ((const char *) s.str, len, sign_len, width, flags);
    }
  return pad (buf, i, sign_len, width, flags);
}

/* ------------------------------------------------------------------
   Parsing.  */

static double
bn_to_double (const bn *a, int bin_exp, bool sticky_in)
{
  /* value = a * 2^bin_exp, rounded to nearest even.  */
  int len = bn_bitlen (a);
  if (len == 0)
    return 0.0;
  uint64_t top;
  bool sticky = sticky_in;
  int shift = len - 54;
  if (shift <= 0)
    {
      top = 0;
      for (int i = len - 1; i >= 0; i--)
	top = (top << 1) | (uint64_t) bn_bit (a, i);
      top <<= -shift;
      bin_exp += shift;
    }
  else
    {
      top = 0;
      for (int i = len - 1; i >= shift; i--)
	top = (top << 1) | (uint64_t) bn_bit (a, i);
      for (int i = shift - 1; i >= 0 && !sticky; i--)
	if (bn_bit (a, i))
	  sticky = true;
      bin_exp += shift;
    }
  /* top has 54 bits: 53 mantissa bits plus one rounding bit.  Handle
     subnormals by shifting further.  */
  int e = bin_exp + 1;	/* Exponent of the value top * 2^(e-1) ... */
  int exp_of_lsb = bin_exp + 1;	/* After dropping the rounding bit.  */
  int extra = 0;
  if (exp_of_lsb < -1074)
    extra = -1074 - exp_of_lsb;
  if (extra > 0)
    {
      if (extra > 60)
	return 0.0;
      for (int i = 0; i < extra && !sticky; i++)
	if (top & (1ULL << i))
	  sticky = true;
      top >>= extra;
      exp_of_lsb += extra;
    }
  bool round = top & 1;
  uint64_t mant = top >> 1;
  if (round && (sticky || (mant & 1)))
    mant++;
  (void) e;
  if (mant == 0)
    return 0.0;
  /* Build the double: mant * 2^exp_of_lsb.  */
  double r = (double) mant;
  int ex = exp_of_lsb;
  while (ex > 0)
    {
      int st = ex > 1000 ? 1000 : ex;
      f64u m;
      m.u = (uint64_t) (st + 1023) << 52;
      r *= m.d;
      ex -= st;
      if (r == __builtin_inf ())
	return r;
    }
  while (ex < 0)
    {
      int st = ex < -1000 ? -1000 : ex;
      f64u m;
      m.u = (uint64_t) (st + 1023) << 52;
      r *= m.d;
      ex -= st;
    }
  return r;
}

double
__v_parse_f64 (const char *s, v_int len, bool *ok)
{
  v_int i = 0;
  *ok = false;
  while (i < len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n'
		     || s[i] == '\r'))
    i++;
  bool neg = false;
  if (i < len && (s[i] == '-' || s[i] == '+'))
    neg = s[i++] == '-';
  /* inf / nan.  */
  if (i + 3 <= len && (s[i] | 32) == 'i' && (s[i + 1] | 32) == 'n'
      && (s[i + 2] | 32) == 'f')
    {
      *ok = true;
      return neg ? -__builtin_inf () : __builtin_inf ();
    }
  if (i + 3 <= len && (s[i] | 32) == 'n' && (s[i + 1] | 32) == 'a'
      && (s[i + 2] | 32) == 'n')
    {
      *ok = true;
      return __builtin_nan ("");
    }
  bn m;
  m.n = 0;
  int digits = 0;
  int dexp = 0;
  bool any = false;
  bool sticky = false;
  while (i < len && ((s[i] >= '0' && s[i] <= '9') || s[i] == '_'))
    {
      if (s[i] != '_')
	{
	  any = true;
	  if (digits < 780)
	    {
	      if (m.n || s[i] != '0')
		{
		  bn_mul_small (&m, 10);
		  bn_add_small (&m, (uint32_t) (s[i] - '0'));
		  digits++;
		}
	    }
	  else
	    {
	      dexp++;
	      if (s[i] != '0')
		sticky = true;
	    }
	}
      i++;
    }
  if (i < len && s[i] == '.')
    {
      i++;
      while (i < len && ((s[i] >= '0' && s[i] <= '9') || s[i] == '_'))
	{
	  if (s[i] != '_')
	    {
	      any = true;
	      if (digits < 780)
		{
		  if (m.n || s[i] != '0')
		    {
		      bn_mul_small (&m, 10);
		      bn_add_small (&m, (uint32_t) (s[i] - '0'));
		      digits++;
		    }
		  dexp--;
		}
	      else if (s[i] != '0')
		sticky = true;
	    }
	  i++;
	}
    }
  if (!any)
    return 0.0;
  if (i < len && (s[i] == 'e' || s[i] == 'E'))
    {
      v_int j = i + 1;
      bool eneg = false;
      if (j < len && (s[j] == '-' || s[j] == '+'))
	eneg = s[j++] == '-';
      if (j < len && s[j] >= '0' && s[j] <= '9')
	{
	  int ev = 0;
	  while (j < len && s[j] >= '0' && s[j] <= '9')
	    {
	      if (ev < 100000)
		ev = ev * 10 + (s[j] - '0');
	      j++;
	    }
	  dexp += eneg ? -ev : ev;
	  i = j;
	}
    }
  *ok = true;
  if (m.n == 0)
    return neg ? -0.0 : 0.0;
  double r;
  if (dexp > 330)
    r = __builtin_inf ();
  else if (dexp < -400 - digits)
    r = 0.0;
  else if (dexp >= 0)
    {
      bn_mul_pow10 (&m, dexp);
      r = bn_to_double (&m, 0, sticky);
    }
  else
    {
      bn den;
      bn_set_u64 (&den, 1);
      bn_mul_pow10 (&den, -dexp);
      int k = 64 + bn_bitlen (&den) - bn_bitlen (&m);
      if (k < 0)
	k = 0;
      bn_shl (&m, k);
      bn q, rem;
      bn_divmod (&m, &den, &q, &rem);
      r = bn_to_double (&q, -k, sticky || !bn_is_zero (&rem));
    }
  return neg ? -r : r;
}

/* F in scientific notation with at most N_DIGIT digits after the point
   (at least 1), as the official strconv module writes it: the digits of
   the shortest decimal number that converts back to F, rounded half up,
   or for a subnormal F, its exact value rounded.  Zero is 0e+00, and the
   infinities +inf and -inf.  For builtin's f64.strsci and the like, and
   for strconv.  */

v_string
__v_float_sci (double f, v_int n_digit, int is_f32)
{
  if (f != f)
    return __v_string_from_cstr ("nan");
  if (f == 0)
    return __v_string_from_cstr (1.0 / f < 0 ? "-0e+00" : "0e+00");
  double max = is_f32 ? 3.4028234663852886e+38 : 1.7976931348623157e+308;
  if (f > max || f < -max)
    return __v_string_from_cstr (f > 0 ? "+inf" : "-inf");
  /* No double has more digits than this.  */
  v_int want = n_digit < 1 ? 1 : n_digit > 1100 ? 1101 : n_digit + 1;
  double min_normal = is_f32 ? 1.1754943508222875e-38
			     : 2.2250738585072014e-308;
  bool subnormal = f > -min_normal && f < min_normal;
  /* The shortest decimal form, scientific or not: its significant
     digits, and the exponent of the first one.  */
  v_string sh = __v_fmt_float (f, 'e', -1, 0, 0, is_f32);
  bool neg = sh.len > 0 && sh.str[0] == '-';
  char all[64];
  v_int n = 0, point = -1, i = neg ? 1 : 0;
  for (; i < sh.len && sh.str[i] != 'e' && sh.str[i] != 'E'; i++)
    if (sh.str[i] == '.')
      point = n;
    else if (n < (v_int) sizeof all)
      all[n++] = (char) sh.str[i];
  if (point < 0)
    point = n;
  v_int e10 = 0;
  if (i < sh.len)
    {
      bool eneg = false;
      i++;
      if (i < sh.len && (sh.str[i] == '-' || sh.str[i] == '+'))
	eneg = sh.str[i++] == '-';
      for (; i < sh.len; i++)
	e10 = e10 * 10 + (sh.str[i] - '0');
      if (eneg)
	e10 = -e10;
    }
  v_int lead = 0;
  while (lead < n - 1 && all[lead] == '0')
    lead++;
  v_int end = n;
  while (end > lead + 1 && all[end - 1] == '0')
    end--;
  if (subnormal && end - lead > want)
    return __v_fmt_float (f, 'e', want - 1, 0, 0, is_f32);
  char d[72];
  v_int nd = end - lead;
  __builtin_memcpy (d, all + lead, (size_t) nd);
  v_int exp = point - lead - 1 + e10;
  if (nd > want)
    {
      bool round_up = d[want] >= '5';
      nd = want;
      if (round_up)
	{
	  v_int k = want - 1;
	  while (k >= 0 && d[k] == '9')
	    d[k--] = '0';
	  if (k >= 0)
	    d[k]++;
	  else
	    {
	      /* 9.99 rounds to 10.0: a larger exponent.  */
	      __builtin_memmove (d + 1, d, (size_t) (want - 1));
	      d[0] = '1';
	      exp++;
	    }
	}
    }
  char out[96];
  v_int o = 0;
  if (neg)
    out[o++] = '-';
  out[o++] = d[0];
  if (nd > 1)
    {
      out[o++] = '.';
      __builtin_memcpy (out + o, d + 1, (size_t) (nd - 1));
      o += nd - 1;
    }
  out[o++] = 'e';
  out[o++] = exp < 0 ? '-' : '+';
  v_int e = exp < 0 ? -exp : exp;
  char eb[8];
  v_int ne = 0;
  do
    eb[ne++] = (char) ('0' + e % 10);
  while ((e /= 10) != 0);
  if (ne < 2)
    out[o++] = '0';
  while (ne > 0)
    out[o++] = eb[--ne];
  return __v_string_from_bytes (out, o);
}

/* The number S of scientific notation in decimal notation, as the
   official strconv module writes it: with all the digits of S, and `.0'
   after an integer.  */

v_string
__v_float_sci_to_decimal (v_string s)
{
  if ((s.len == 3 && __builtin_memcmp (s.str, "inf", 3) == 0)
      || (s.len > 2 && (s.str[0] == 'n' || s.str[1] == 'i')))
    return s;
  bool neg = false;
  v_int nd = 0, point = -1, i = 0;
  uint8_t *digits = (uint8_t *) __v_alloc_noscan (s.len + 1);
  while (i < s.len)
    {
      uint8_t c = s.str[i++];
      if (c == '-')
	neg = true;
      else if (c == '+')
	;
      else if (c >= '0' && c <= '9')
	digits[nd++] = c;
      else if (c == '.')
	point = nd;
      else if (c == 'e')
	break;
      else
	return __v_string_from_cstr ("Float conversion error!!");
    }
  if (point < 0)
    point = nd;
  v_int exp = 0;
  bool exp_neg = false;
  if (i < s.len && (s.str[i] == '-' || s.str[i] == '+'))
    exp_neg = s.str[i++] == '-';
  for (; i < s.len; i++)
    exp = exp * 10 + (s.str[i] - '0');
  if (exp_neg)
    exp = -exp;
  /* The decimal point moves by the exponent.  */
  v_int p = point + exp;
  v_int cap = nd + (p < 0 ? -p : p) + 4;
  uint8_t *b = (uint8_t *) __v_alloc_noscan (cap);
  v_int o = 0;
  if (neg)
    b[o++] = '-';
  if (p <= 0)
    {
      b[o++] = '0';
      b[o++] = '.';
      for (v_int k = 0; k < -p; k++)
	b[o++] = '0';
      __builtin_memcpy (b + o, digits, (size_t) nd);
      o += nd;
    }
  else if (p >= nd)
    {
      __builtin_memcpy (b + o, digits, (size_t) nd);
      o += nd;
      for (v_int k = nd; k < p; k++)
	b[o++] = '0';
      b[o++] = '.';
      b[o++] = '0';
    }
  else
    {
      __builtin_memcpy (b + o, digits, (size_t) p);
      o += p;
      b[o++] = '.';
      __builtin_memcpy (b + o, digits + p, (size_t) (nd - p));
      o += nd - p;
    }
  return __v_string_from_bytes (b, o);
}

#endif /* !LIBV_NO_FLOAT */
