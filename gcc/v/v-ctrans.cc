/* The C rules of the scalars of translated files, for the V front end.
   Copyright (C) 2026 Free Software Foundation, Inc.

This file is part of GCC.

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

/* Files marked @[translated], which C2V makes of C code, keep C's rules
   for their scalars, as V's documentation and the official compiler have
   them.  Numbers, enums and bools convert to one another where a value
   is assigned, passed, returned or cast, a bool being whether a value is
   not zero; they mix in arithmetic, comparisons and bitwise operations
   by C's usual arithmetic conversions, which first make an int of what is
   narrower than one, and of bools and enums; scalars and references are
   conditions; and V's int is C's, of 32 bits, in conversions to it and in
   its operations.  The literals of numbers too wide for an int have the
   types that C gives them.  */

#include "v-system.h"
#include "fold-const.h"
#include "stor-layout.h"
#include "tree-iterator.h"
#include "v-lower.h"

namespace vfe {

bool
translated_code (FnCtx &fc)
{
  return fc.file && fc.file->is_translated;
}

bool
c_scalar (VType *t)
{
  t = t ? unalias (t) : nullptr;
  return t && (t->kind == TK_INT || t->kind == TK_INT_LIT
	       || t->kind == TK_BOOL || t->kind == TK_FLOAT
	       || t->kind == TK_FLOAT_LIT || t->kind == TK_ENUM);
}

bool
c_floating (VType *t)
{
  t = unalias (t);
  return t->kind == TK_FLOAT || t->kind == TK_FLOAT_LIT;
}

/* The type that the enum T is of.  */

static VType *
enum_base (VType *t)
{
  return t->en && t->en->base ? t->en->base : bt.int_;
}

int
c_bits (VType *t)
{
  t = unalias (t);
  if (t == bt.int_ || t->kind == TK_INT_LIT)
    return 32;
  if (t->kind == TK_BOOL)
    return 1;
  if (t->kind == TK_ENUM)
    return c_bits (enum_base (t));
  return t->bits ? t->bits : (int) TYPE_PRECISION (gcc_type (t));
}

static bool
c_signed (VType *t)
{
  t = unalias (t);
  if (t->kind == TK_INT_LIT)
    return true;
  if (t->kind == TK_ENUM)
    return c_signed (enum_base (t));
  return t->kind == TK_INT && t->is_signed;
}

/* The integer type of BITS bits, signed or not.  */

static VType *
int_of_width (int bits, bool is_signed)
{
  switch (bits)
    {
    case 8: return is_signed ? bt.i8 : bt.u8;
    case 16: return is_signed ? bt.i16 : bt.u16;
    case 32: return is_signed ? bt.i32 : bt.u32;
    case 64: return is_signed ? bt.i64 : bt.u64;
    case 128: return is_signed ? bt.i128 : bt.u128;
    default: return nullptr;
    }
}

/* The type that C's integer promotions give a value of the scalar T: an
   int of what is narrower than one, a bool included, and of an enum, of
   the type that it is of, unless it is narrower.  */

VType *
c_promote (VType *t)
{
  VType *u = unalias (t);
  if (u->kind == TK_INT_LIT)
    return bt.int_;
  if (u->kind == TK_ENUM)
    u = unalias (enum_base (u));
  if (u->kind == TK_BOOL || (u->kind == TK_INT && c_bits (u) < 32))
    return bt.i32;
  if (u->kind == TK_FLOAT_LIT)
    return bt.f64;
  return u;
}

/* The type of C's usual arithmetic conversions of the scalars A and B.
   Of two integer types of a width and a sign, V's int is taken.  */

VType *
c_common (VType *a, VType *b)
{
  if (c_floating (a) || c_floating (b))
    {
      VType *fa = c_floating (a) ? c_promote (a) : nullptr;
      VType *fb = c_floating (b) ? c_promote (b) : nullptr;
      return fa == bt.f64 || fb == bt.f64 ? bt.f64 : bt.f32;
    }
  VType *pa = c_promote (a), *pb = c_promote (b);
  if (pa == pb)
    return pa;
  int wa = c_bits (pa), wb = c_bits (pb);
  bool sa = c_signed (pa), sb = c_signed (pb);
  if (sa == sb)
    {
      if (wa != wb)
	return wa > wb ? pa : pb;
      return pb == bt.int_ ? pb : pa;
    }
  VType *s = sa ? pa : pb, *u = sa ? pb : pa;
  return c_bits (u) >= c_bits (s) ? u : s;
}

/* The unsigned type of the width of the integer type T.  */

VType *
c_unsigned_of (VType *t)
{
  VType *r = int_of_width (c_bits (t), false);
  return r ? r : t;
}

/* V's int V narrowed to the width of C's int, as conversions to it and
   its operations give it.  */

Value
c_narrow_int (Value v)
{
  if (!v.ok () || unalias (v.type) != bt.int_)
    return v;
  tree gt = TREE_TYPE (v.t);
  tree n = fold_convert (gcc_type (bt.i32), v.t);
  return Value (fold_convert (gt, n), v.type);
}

Value
c_truth (FnCtx &, Value v)
{
  if (!v.ok ())
    return v;
  VType *u = unalias (v.type);
  if (u->kind == TK_BOOL)
    return Value (fold_convert (gcc_type (bt.bool_), v.t), bt.bool_);
  tree t = TREE_TYPE (v.t);
  tree zero = c_floating (u) ? build_real (t, dconst0)
	      : POINTER_TYPE_P (t) ? fold_convert (t, null_pointer_node)
	      : build_int_cst (t, 0);
  return Value (fold_convert (gcc_type (bt.bool_),
			      fold_build2 (NE_EXPR, boolean_type_node, v.t,
					   zero)), bt.bool_);
}

Value
c_convert (FnCtx &fc, Value v, VType *to)
{
  if (!v.ok ())
    return v;
  VType *tu = unalias (to);
  if (tu->kind == TK_BOOL)
    {
      Value b = c_truth (fc, v);
      return Value (b.t, to);
    }
  tree gt = gcc_type (to);
  tree x = v.t;
  /* A float converts to an integer, toward zero.  */
  if (c_floating (v.type) && !c_floating (tu))
    x = fold_build1 (FIX_TRUNC_EXPR, tu == bt.int_ ? gcc_type (bt.i32) : gt,
		     x);
  if (tu == bt.int_)
    return Value (fold_convert (gt, fold_convert (gcc_type (bt.i32), x)),
		  to);
  return Value (fold_convert (gt, x), to);
}

/* The literal of the integer V, of the text TEXT, whose value is too wide
   for an int, of the type that C gives it: a hexadecimal, octal or binary
   one of an unsigned int if it fits one, otherwise of a long, and if it
   does not fit one either, of an unsigned long.  */

Value
c_wide_literal (const std::string &text, Value v)
{
  if (!v.ok () || v.type->kind != TK_INT_LIT || TREE_CODE (v.t) != INTEGER_CST)
    return v;
  widest_int w = wi::to_widest (v.t);
  bool fits = wi::fits_shwi_p (w);
  HOST_WIDE_INT x = fits ? w.to_shwi () : 0;
  if (fits && x >= -2147483648LL && x <= 2147483647LL)
    return v;
  bool radix = text.size () > 1 && text[0] == '0'
	       && (text[1] == 'x' || text[1] == 'X' || text[1] == 'o'
		   || text[1] == 'O' || text[1] == 'b' || text[1] == 'B');
  VType *t;
  if (radix && fits && x >= 0 && x <= 0xffffffffLL)
    t = bt.u32;
  else if (fits)
    t = bt.i64;
  else
    t = bt.u64;
  return Value (wide_int_to_tree (gcc_type (t), w), t);
}

} // namespace vfe
