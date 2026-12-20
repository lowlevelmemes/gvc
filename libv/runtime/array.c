/* array.c -- Dynamic arrays of the V run time.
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

/* Element sizes are passed by the compiler with every call, so a zero
   initialized array header is a valid empty array.  The flags are the
   bits of the builtin module's ArrayFlags, as in the official one:
   F_NOSLICES arrays, which no slice shares, free their storage when they
   grow if issue-compatible, F_NOGROW arrays never grow, F_NOFREE ones keep
   their elements
   when they are freed, F_NOSCAN marks elements that contain no pointers,
   and F_SLICE slices, whose elements belong to the array that they were
   taken from until they grow.  OFFSET is the number of bytes before DATA
   that drop() and pop_left() took from the storage.  */

#define F_NOSLICES 1
#define F_NOGROW 4
#define F_NOFREE 8
#define F_NOSCAN 32
#define F_SLICE 64

static void *
alloc_elems (v_int n, v_int esize, int noscan)
{
  v_int bytes = __v_size (n, esize);
  return noscan ? __v_alloc_noscan (bytes) : __v_alloc (bytes);
}

v_array
__v_array_new (v_int len, v_int cap, v_int esize, int noscan)
{
  v_array a;
  if (len < 0)
    {
      v_string parts[2] = { V_LIT ("negative .len:"), __v_i64_str (len) };
      __v_panic (__v_string_concat (parts[0], parts[1]));
    }
  if (cap < 0)
    {
      v_string parts[2] = { V_LIT ("negative .cap:"), __v_i64_str (cap) };
      __v_panic (__v_string_concat (parts[0], parts[1]));
    }
  if (cap < len)
    cap = len;
  a.data = cap > 0 ? alloc_elems (cap, esize, noscan) : (void *) 0;
  a.offset = 0;
  a.len = len;
  a.cap = cap;
  a.flags = noscan ? F_NOSCAN : 0;
  a.element_size = esize;
  return a;
}

v_array
__v_array_new_init (v_int len, v_int cap, v_int esize, const void *init,
		    int noscan)
{
  v_array a = __v_array_new (len, cap, esize, noscan);
  uint8_t *d = (uint8_t *) a.data;
  for (v_int i = 0; i < len; i++)
    __builtin_memcpy (d + i * esize, init, (size_t) esize);
  return a;
}

v_array
__v_array_from (v_int len, v_int esize, const void *data, int noscan)
{
  v_array a = __v_array_new (len, len, esize, noscan);
  if (len > 0)
    __builtin_memcpy (a.data, data, (size_t) (len * esize));
  return a;
}

void
__v_array_ensure_cap (v_array *a, v_int cap, v_int esize)
{
  if (cap <= a->cap)
    return;
  if (a->flags & F_NOGROW)
    __v_panic (__v_string_concat (V_LIT ("array.ensure_cap: array with the "
					 "flag `.nogrow` cannot grow in "
					 "size, array required new size:"),
				  __v_i64_str (cap)));
  v_int ncap = a->cap > 0 ? a->cap : 2;
  while (ncap < cap)
    if (__builtin_mul_overflow (ncap, 2, &ncap))
      ncap = cap;
  void *nd;
  if (__v_gc_mode == 1 && __v_free_on_growth && a->data && a->cap > 0
      && !(a->flags & F_SLICE) && a->offset == 0)
    {
      /* As with the official V compiler's -gc none, the elements move,
	 and copies of the array, which share the old storage, are left
	 dangling.  */
      nd = __v_realloc (a->data, a->cap * esize, __v_size (ncap, esize));
      __builtin_memset ((uint8_t *) nd + a->cap * esize, 0,
			(size_t) ((ncap - a->cap) * esize));
    }
  else
    {
      /* The old storage is left as it is, also without a garbage
	 collector: copies of the array, which share it, still use it.  */
      nd = alloc_elems (ncap, esize, a->flags & F_NOSCAN);
      if (a->len > 0)
	__builtin_memcpy (nd, a->data, (size_t) (a->len * esize));
      /* As with the official compiler, an array that no slice shares
	 frees its old storage, which a copy of the array, or of what holds it,
	 may still use.  */
      if (a->data && (a->flags & F_NOSLICES) && !(a->flags & F_SLICE)
	  && __v_issue_compatible ())
	__v_free ((uint8_t *) a->data - a->offset);
    }
  a->data = nd;
  a->offset = 0;
  a->cap = ncap;
  a->flags &= ~F_SLICE;
  a->element_size = esize;
}

/* array.free(): frees the elements of an array and leaves it empty.  As
   in the official builtin module, an F_NOFREE array, or a slice, whose
   elements belong to another array, is left as it is.  */

void
__v_array_free (v_array *a)
{
  /* As with the official compiler, a slice, which only borrows the
     storage of another array, is left as it is.  */
  if (a->flags & (F_NOFREE | F_SLICE))
    return;
  if (a->data)
    __v_free ((uint8_t *) a->data - a->offset);
  a->data = 0;
  a->offset = 0;
  a->len = 0;
  a->cap = 0;
}

/* Room for NEED elements in A.  As with the official compiler, a slice,
   whose elements belong to the array that it was taken from, gets elements
   of its own, also where its capacity has room for them: its length can
   have been cut in unsafe code.  */

static void
make_room (v_array *a, v_int need, v_int esize)
{
  if (need > a->cap)
    {
      __v_array_ensure_cap (a, need, esize);
      return;
    }
  if (a->flags & F_SLICE)
    {
      void *nd = alloc_elems (a->cap, esize, a->flags & F_NOSCAN);
      if (a->len > 0)
	__builtin_memcpy (nd, a->data, (size_t) (a->len * esize));
      a->data = nd;
      a->offset = 0;
      a->flags &= ~F_SLICE;
    }
}

void
__v_array_push (v_array *a, const void *elem, v_int esize)
{
  make_room (a, a->len + 1, esize);
  __builtin_memcpy ((uint8_t *) a->data + a->len * esize, elem,
		    (size_t) esize);
  a->len++;
}

void
__v_array_push_many (v_array *a, const void *src, v_int n, v_int esize)
{
  if (n <= 0)
    return;
  if (a->len + n > a->cap || (a->flags & F_SLICE))
    {
      /* SRC may point into A itself.  */
      v_array old = *a;
      make_room (a, a->len + n, esize);
      if ((const uint8_t *) src >= (const uint8_t *) old.data
	  && (const uint8_t *) src < (const uint8_t *) old.data
				     + old.len * esize)
	src = (const uint8_t *) a->data
	      + ((const uint8_t *) src - (const uint8_t *) old.data);
    }
  __builtin_memmove ((uint8_t *) a->data + a->len * esize, src,
		     (size_t) (n * esize));
  a->len += n;
}

/* a.try_push(x) and a.try_insert(i, x): add an element without growing
   the array, or fail if it is full or a slice, or if I is out of it.  */

bool
__v_array_try_insert (v_array *a, v_int idx, const void *elem, v_int esize)
{
  if (idx < 0 || idx > a->len || a->len >= a->cap || (a->flags & F_SLICE))
    return false;
  uint8_t *d = (uint8_t *) a->data;
  __builtin_memmove (d + (idx + 1) * esize, d + idx * esize,
		     (size_t) ((a->len - idx) * esize));
  __builtin_memcpy (d + idx * esize, elem, (size_t) esize);
  a->len++;
  return true;
}

bool
__v_array_try_push (v_array *a, const void *elem, v_int esize)
{
  return __v_array_try_insert (a, a->len, elem, esize);
}

/* a.pop_left(): remove the first element, into OUT.  */

void
__v_array_pop_left (v_array *a, void *out, v_int esize)
{
  if (a->len == 0)
    __v_panic_cstr ("array.pop_left: array is empty");
  __builtin_memcpy (out, a->data, (size_t) esize);
  __v_array_drop (a, 1, esize);
}

/* a.drop(n): remove the first N elements, or all of them.  As with the
   official compiler, the array then starts at the element after them, in
   the same storage, without moving the others.  */

void
__v_array_drop (v_array *a, v_int n, v_int esize)
{
  if (n <= 0)
    return;
  if (n > a->len)
    n = a->len;
  if (n == 0)
    return;
  a->data = (uint8_t *) a->data + n * esize;
  a->offset += n * esize;
  a->len -= n;
  a->cap -= n;
}

void
__v_array_insert (v_array *a, v_int idx, const void *elem, v_int esize)
{
  __v_array_insert_many (a, idx, elem, 1, esize);
}

void
__v_array_insert_many (v_array *a, v_int idx, const void *src, v_int n,
		       v_int esize)
{
  if (idx < 0 || idx > a->len)
    __v_panic_index (idx, a->len, 5);
  if (n <= 0)
    return;
  /* Copy the source first: it may alias the array.  */
  void *tmp = __v_alloc (__v_size (n, esize));
  __builtin_memcpy (tmp, src, (size_t) (n * esize));
  make_room (a, a->len + n, esize);
  uint8_t *d = (uint8_t *) a->data;
  __builtin_memmove (d + (idx + n) * esize, d + idx * esize,
		     (size_t) ((a->len - idx) * esize));
  __builtin_memcpy (d + idx * esize, tmp, (size_t) (n * esize));
  a->len += n;
}

void
__v_array_delete (v_array *a, v_int idx, v_int count, v_int esize)
{
  if (idx < 0 || count < 0 || idx > a->len || count > a->len - idx)
    __v_panic_index (idx, a->len, 4);
  if (count == 0)
    return;
  /* As with the official V compiler, the elements move in place, but for a
     slice, whose elements belong to the array that it was taken from: it
     gets elements of its own.  Those left behind it clears.  Here a `mut'
     parameter can still refer to one, whose references would be null.  */
  if (a->flags & F_SLICE)
    *a = __v_array_clone (*a, esize);
  uint8_t *d = (uint8_t *) a->data;
  __builtin_memmove (d + idx * esize, d + (idx + count) * esize,
		     (size_t) ((a->len - idx - count) * esize));
  if ((a->flags & F_NOSCAN) || __v_issue_compatible ())
    __builtin_memset (d + (a->len - count) * esize, 0,
		      (size_t) (count * esize));
  a->len -= count;
}

void
__v_array_clear (v_array *a)
{
  a->len = 0;
}

void
__v_array_trim (v_array *a, v_int len)
{
  if (len < 0)
    __v_panic_cstr ("array.trim: negative length");
  if (len < a->len)
    a->len = len;
}

void
__v_array_pop (v_array *a, void *out, v_int esize)
{
  if (a->len == 0)
    __v_panic_cstr ("array.pop: array is empty");
  a->len--;
  __builtin_memcpy (out, (uint8_t *) a->data + a->len * esize,
		    (size_t) esize);
}

void
__v_array_delete_last (v_array *a, v_int esize)
{
  if (a->len == 0)
    __v_panic_cstr ("array.delete_last: array is empty");
  __v_array_delete (a, a->len - 1, 1, esize);
}

v_array
__v_array_slice (v_array a, v_int lo, v_int hi, v_int esize)
{
  if (lo < 0 || hi > a.len || lo > hi)
    __v_panic_slice (lo, hi, a.len);
  v_array r;
  r.data = a.data ? (uint8_t *) a.data + lo * esize : a.data;
  r.offset = 0;
  r.len = hi - lo;
  /* cap == len: growing the slice copies it.  */
  r.cap = hi - lo;
  r.flags = a.flags | F_SLICE;
  r.element_size = esize;
  return r;
}

v_array
__v_array_slice_gated (v_array a, v_int lo, v_int hi, int has_lo,
		       int has_hi, v_int esize)
{
  if (!has_lo)
    lo = 0;
  if (!has_hi)
    hi = a.len;
  if (lo < 0)
    lo += a.len;
  if (hi < 0)
    hi += a.len;
  if (lo < 0)
    lo = 0;
  if (hi > a.len)
    hi = a.len;
  if (lo >= hi)
    {
      v_array r = { 0, 0, 0, 0, a.flags & F_NOSCAN, esize };
      return r;
    }
  return __v_array_slice (a, lo, hi, esize);
}

v_array
__v_array_clone (v_array a, v_int esize)
{
  return __v_array_from (a.len, esize, a.data, a.flags & F_NOSCAN);
}

/* a.clone_to_depth (DEPTH) of the official builtin module, which is
   unsafe: a copy of A with its capacity, with, for a DEPTH above 0, copies
   of its elements when they are arrays (KINDS[0] is 'a'), cloned to DEPTH
   - 1 with the kinds of their elements in the rest of KINDS, or strings
   (KINDS[0] is 's').  */

v_array
__v_array_clone_depth (v_array a, v_int esize, v_int depth,
		       const char *kinds)
{
  v_array r = __v_array_new (a.len, a.cap, esize, a.flags & F_NOSCAN);
  char k = kinds ? kinds[0] : 0;
  if (depth > 0 && k == 'a')
    {
      for (v_int i = 0; i < a.len; i++)
	{
	  v_array e = ((v_array *) a.data)[i];
	  ((v_array *) r.data)[i]
	    = __v_array_clone_depth (e, e.element_size, depth - 1, kinds + 1);
	}
      return r;
    }
  if (depth > 0 && k == 's')
    {
      for (v_int i = 0; i < a.len; i++)
	{
	  v_string e = ((v_string *) a.data)[i];
	  ((v_string *) r.data)[i] = __v_string_from_bytes (e.str, e.len);
	}
      return r;
    }
  if (a.data && a.cap > 0)
    __builtin_memcpy (r.data, a.data, (size_t) (a.cap * esize));
  return r;
}

/* a.repeat_to_depth (N, DEPTH): A repeated N times, with copies of A
   cloned to DEPTH (see __v_array_clone_depth) when DEPTH is above 0.  */

v_array
__v_array_repeat_depth (v_array a, v_int n, v_int esize, v_int depth,
			const char *kinds)
{
  if (n < 0)
    __v_panic_cstr ("array.repeat: count is negative");
  v_int len = __v_size (n, a.len);
  v_array r = __v_array_new (len, len, esize,
			     depth == 0 && (a.flags & F_NOSCAN));
  for (v_int i = 0; i < n && a.len > 0; i++)
    {
      v_array src = depth > 0 ? __v_array_clone_depth (a, esize, depth, kinds)
			      : a;
      __builtin_memcpy ((uint8_t *) r.data + i * a.len * esize, src.data,
			(size_t) (a.len * esize));
    }
  return r;
}

/* a.reset (): zeros in the elements.  */

void
__v_array_reset (v_array *a, v_int esize)
{
  if (a->data && a->len > 0)
    __builtin_memset (a->data, 0, (size_t) (a->len * esize));
}

/* a.pointers (): the addresses of the elements.  */

v_array
__v_array_pointers (v_array a, v_int esize)
{
  v_array r = __v_array_new (a.len, a.len, sizeof (void *), 0);
  for (v_int i = 0; i < a.len; i++)
    ((void **) r.data)[i] = (uint8_t *) a.data + i * esize;
  return r;
}

v_array
__v_array_reverse (v_array a, v_int esize)
{
  v_array r = __v_array_new (a.len, a.len, esize, a.flags & F_NOSCAN);
  for (v_int i = 0; i < a.len; i++)
    __builtin_memcpy ((uint8_t *) r.data + i * esize,
		      (uint8_t *) a.data + (a.len - 1 - i) * esize,
		      (size_t) esize);
  return r;
}

void
__v_array_reverse_in_place (v_array *a, v_int esize)
{
  uint8_t tmp[256];
  uint8_t *t = esize <= 256 ? tmp : (uint8_t *) __v_alloc (esize);
  uint8_t *d = (uint8_t *) a->data;
  for (v_int i = 0, j = a->len - 1; i < j; i++, j--)
    {
      __builtin_memcpy (t, d + i * esize, (size_t) esize);
      __builtin_memcpy (d + i * esize, d + j * esize, (size_t) esize);
      __builtin_memcpy (d + j * esize, t, (size_t) esize);
    }
}

v_array
__v_array_repeat (v_array a, v_int n, v_int esize)
{
  if (n < 0)
    __v_panic_cstr ("array.repeat: count is negative");
  v_int len = __v_size (n, a.len);
  v_array r = __v_array_new (len, len, esize, a.flags & F_NOSCAN);
  for (v_int i = 0; i < n && a.len > 0; i++)
    __builtin_memcpy ((uint8_t *) r.data + i * a.len * esize, a.data,
		      (size_t) (a.len * esize));
  return r;
}

/* A stable bottom-up merge sort, the one V's library uses, so that the
   order is the same even for inconsistent comparisons: in a merge, the
   right element goes first exactly when CMP (left, right, CTX) > 0.  */

void
__v_array_sort_ctx (v_array *a, v_int esize,
		    int (*cmp) (const void *, const void *, void *),
		    void *ctx)
{
  v_int n = a->len;
  if (n < 2 || esize == 0)
    return;
  uint8_t *src = (uint8_t *) a->data;
  uint8_t *dst = (uint8_t *) __v_alloc (n * esize);
  uint8_t *base = src;
  for (v_int width = 1; width < n; width += width)
    {
      for (v_int left = 0; left < n; left += width + width)
	{
	  v_int mid = left + width < n ? left + width : n;
	  v_int right = left + width + width < n ? left + width + width : n;
	  v_int i = left, j = mid, k = left;
	  while (i < mid && j < right)
	    {
	      if (cmp (src + i * esize, src + j * esize, ctx) <= 0)
		__builtin_memcpy (dst + (k++) * esize, src + (i++) * esize,
				  (size_t) esize);
	      else
		__builtin_memcpy (dst + (k++) * esize, src + (j++) * esize,
				  (size_t) esize);
	    }
	  if (i < mid)
	    __builtin_memcpy (dst + k * esize, src + i * esize,
			      (size_t) ((mid - i) * esize));
	  else if (j < right)
	    __builtin_memcpy (dst + k * esize, src + j * esize,
			      (size_t) ((right - j) * esize));
	}
      uint8_t *t = src;
      src = dst;
      dst = t;
    }
  if (src != base)
    __builtin_memcpy (base, src, (size_t) (n * esize));
}

/* The comparison of __v_array_sort, which takes no context.  */

struct sort_cmp2
{
  int (*cmp) (const void *, const void *);
};

static int
sort_call_cmp2 (const void *x, const void *y, void *ctx)
{
  return ((struct sort_cmp2 *) ctx)->cmp (x, y);
}

void
__v_array_sort (v_array *a, v_int esize,
		int (*cmp) (const void *, const void *))
{
  struct sort_cmp2 c = { cmp };
  __v_array_sort_ctx (a, esize, sort_call_cmp2, &c);
}

v_string
__v_array_join (v_array strs, v_string sep)
{
  v_string *s = (v_string *) strs.data;
  if (strs.len == 0)
    return V_LIT ("");
  v_int total = __v_size (strs.len - 1, sep.len);
  for (v_int i = 0; i < strs.len; i++)
    total += s[i].len;
  v_string r = __v_string_new_len (total);
  v_int pos = 0;
  for (v_int i = 0; i < strs.len; i++)
    {
      if (i > 0 && sep.len > 0)
	{
	  __builtin_memcpy (r.str + pos, sep.str, (size_t) sep.len);
	  pos += sep.len;
	}
      if (s[i].len > 0)
	__builtin_memcpy (r.str + pos, s[i].str, (size_t) s[i].len);
      pos += s[i].len;
    }
  return r;
}

bool
__v_array_eq_bytes (v_array a, v_array b, v_int esize)
{
  if (a.len != b.len)
    return false;
  if (a.len == 0)
    return true;
  return __builtin_memcmp (a.data, b.data, (size_t) (a.len * esize)) == 0;
}

v_int
__v_array_index_bytes (v_array a, const void *elem, v_int esize)
{
  for (v_int i = 0; i < a.len; i++)
    if (__builtin_memcmp ((uint8_t *) a.data + i * esize, elem,
			  (size_t) esize) == 0)
      return i;
  return -1;
}

v_int
__v_copy (void *dst, v_int dst_len, const void *src, v_int src_len,
	  v_int esize)
{
  v_int n = dst_len < src_len ? dst_len : src_len;
  if (n > 0)
    __builtin_memmove (dst, src, (size_t) (n * esize));
  return n;
}
