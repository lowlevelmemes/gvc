/* map.c -- Insertion ordered hash maps of the V run time.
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

/* A V map value is a pointer to this structure; a null pointer is an
   empty map.  Entries are kept in insertion order in parallel arrays;
   an open addressing index maps hashes to entries.  Deleted entries stay
   as holes until the next rebuild.  */

typedef struct v_map
{
  v_int key_size;
  v_int val_size;
  int key_is_string;
  v_int len;		/* Live entries.  */
  v_int used;		/* Entries including deleted ones.  */
  v_int cap;		/* Entry capacity.  */
  uint8_t *keys;
  uint8_t *vals;
  uint8_t *deleted;
  uint64_t *hashes;
  v_int *index;		/* Entry index + 1, 0 when empty.  */
  v_int index_cap;	/* Power of two.  */
} v_map;

static uint64_t
key_hash (const v_map *m, const void *key)
{
  if (m->key_is_string)
    return __v_string_hash (*(const v_string *) key);
  return __v_hash_bytes (key, (size_t) m->key_size);
}

static bool
key_eq (const v_map *m, const void *a, const void *b)
{
  if (m->key_is_string)
    return __v_string_eq (*(const v_string *) a, *(const v_string *) b);
  return __builtin_memcmp (a, b, (size_t) m->key_size) == 0;
}

void *
__v_map_new (v_int key_size, v_int val_size, int key_is_string)
{
  v_map *m = (v_map *) __v_alloc (sizeof (v_map));
  m->key_size = key_size;
  m->val_size = val_size;
  m->key_is_string = key_is_string;
  return m;
}

static void
rebuild_index (v_map *m, v_int index_cap)
{
  m->index = (v_int *) __v_alloc_noscan (index_cap * (v_int) sizeof (v_int));
  m->index_cap = index_cap;
  for (v_int i = 0; i < m->used; i++)
    {
      if (m->deleted[i])
	continue;
      v_int mask = index_cap - 1;
      v_int pos = (v_int) (m->hashes[i] & (uint64_t) mask);
      while (m->index[pos])
	pos = (pos + 1) & mask;
      m->index[pos] = i + 1;
    }
}

/* Compact the deleted entries away, with room for NCAP entries.  */

static void
grow_to (v_map *m, v_int ncap)
{
  /* The index, which is the largest, is less than four times as long.  */
  (void) __v_size (ncap, 4 * (v_int) sizeof (v_int));
  uint8_t *nk = (uint8_t *) __v_alloc (__v_size (ncap, m->key_size));
  uint8_t *nv = (uint8_t *) __v_alloc (__v_size (ncap, m->val_size
						 ? m->val_size : 1));
  uint8_t *nd = (uint8_t *) __v_alloc_noscan (ncap);
  uint64_t *nh = (uint64_t *) __v_alloc_noscan (__v_size (ncap, 8));
  v_int j = 0;
  for (v_int i = 0; i < m->used; i++)
    {
      if (m->deleted[i])
	continue;
      __builtin_memcpy (nk + j * m->key_size, m->keys + i * m->key_size,
			(size_t) m->key_size);
      if (m->val_size)
	__builtin_memcpy (nv + j * m->val_size, m->vals + i * m->val_size,
			  (size_t) m->val_size);
      nh[j] = m->hashes[i];
      j++;
    }
  m->keys = nk;
  m->vals = nv;
  m->deleted = nd;
  m->hashes = nh;
  m->cap = ncap;
  m->used = j;
  m->len = j;
  v_int icap = 16;
  while (icap < ncap * 2)
    icap *= 2;
  rebuild_index (m, icap);
}

static void
grow (v_map *m)
{
  /* Compact deleted entries, then make room.  */
  v_int ncap = m->cap ? m->cap * 2 : 8;
  if (m->len * 2 < m->used && m->cap)
    ncap = m->cap;
  grow_to (m, ncap);
}

static v_int
find (const v_map *m, const void *key, uint64_t h)
{
  if (!m || m->len == 0 || !m->index)
    return -1;
  v_int mask = m->index_cap - 1;
  v_int pos = (v_int) (h & (uint64_t) mask);
  for (;;)
    {
      v_int e = m->index[pos];
      if (e == 0)
	return -1;
      e--;
      if (!m->deleted[e] && m->hashes[e] == h
	  && key_eq (m, m->keys + e * m->key_size, key))
	return e;
      pos = (pos + 1) & mask;
    }
}

void *
__v_map_get (void *mp, const void *key)
{
  v_map *m = (v_map *) mp;
  if (!m || m->len == 0)
    return 0;
  v_int e = find (m, key, key_hash (m, key));
  if (e < 0)
    return 0;
  return m->vals + e * m->val_size;
}

static void *
insert_new (v_map *m, const void *key, uint64_t h)
{
  if (m->used >= m->cap)
    grow (m);
  v_int e = m->used++;
  __builtin_memcpy (m->keys + e * m->key_size, key, (size_t) m->key_size);
  if (m->val_size)
    __builtin_memset (m->vals + e * m->val_size, 0, (size_t) m->val_size);
  m->deleted[e] = 0;
  m->hashes[e] = h;
  m->len++;
  v_int mask = m->index_cap - 1;
  v_int pos = (v_int) (h & (uint64_t) mask);
  while (m->index[pos])
    pos = (pos + 1) & mask;
  m->index[pos] = e + 1;
  return m->vals + e * m->val_size;
}

void *
__v_map_get_or_insert (void **mp, const void *key, v_int key_size,
		       v_int val_size, int key_is_string)
{
  v_map *m = (v_map *) *mp;
  if (!m)
    {
      m = (v_map *) __v_map_new (key_size, val_size, key_is_string);
      *mp = m;
    }
  uint64_t h = key_hash (m, key);
  v_int e = find (m, key, h);
  if (e >= 0)
    return m->vals + e * m->val_size;
  return insert_new (m, key, h);
}

void
__v_map_set (void **mp, const void *key, const void *val, v_int key_size,
	     v_int val_size, int key_is_string)
{
  void *p = __v_map_get_or_insert (mp, key, key_size, val_size,
				   key_is_string);
  if (val_size)
    __builtin_memcpy (p, val, (size_t) val_size);
}

/* m.reserve(n): room for N entries in all, so that adding them does not
   grow the map.  */

void
__v_map_reserve (void **mp, v_int n, v_int key_size, v_int val_size,
		 int key_is_string)
{
  v_map *m = (v_map *) *mp;
  if (!m)
    {
      m = (v_map *) __v_map_new (key_size, val_size, key_is_string);
      *mp = m;
    }
  if (n > m->cap)
    grow_to (m, n);
}

/* m.try_put(key, value): set the entry of KEY, unless it is a new one
   for which the map would have to grow, as it would in a map that has had
   no room yet.  */

bool
__v_map_try_put (void **mp, const void *key, const void *val,
		 v_int key_size, v_int val_size, int key_is_string)
{
  (void) key_size;
  (void) key_is_string;
  v_map *m = (v_map *) *mp;
  if (!m || !m->cap)
    return false;
  uint64_t h = key_hash (m, key);
  v_int e = find (m, key, h);
  void *p;
  if (e >= 0)
    p = m->vals + e * m->val_size;
  else if (m->used < m->cap)
    p = insert_new (m, key, h);
  else
    return false;
  if (val_size)
    __builtin_memcpy (p, val, (size_t) val_size);
  return true;
}

bool
__v_map_delete (void *mp, const void *key)
{
  v_map *m = (v_map *) mp;
  if (!m)
    return false;
  v_int e = find (m, key, key_hash (m, key));
  if (e < 0)
    return false;
  m->deleted[e] = 1;
  m->len--;
  return true;
}

v_int
__v_map_len (void *mp)
{
  v_map *m = (v_map *) mp;
  return m ? m->len : 0;
}

v_array
__v_map_keys (void *mp)
{
  v_map *m = (v_map *) mp;
  if (!m)
    {
      v_array a = { 0, 0, 0, 0, 0, 0 };
      return a;
    }
  v_array a = __v_array_new (0, m->len, m->key_size, 0);
  for (v_int i = 0; i < m->used; i++)
    if (!m->deleted[i])
      __v_array_push (&a, m->keys + i * m->key_size, m->key_size);
  return a;
}

/* Call FN for each value of the map MP, to release it.  */

void
__v_drop_map (void *mp, void (*fn) (void *))
{
  v_map *m = (v_map *) mp;
  for (v_int i = 0; m && i < m->used; i++)
    if (!m->deleted[i])
      fn (m->vals + i * m->val_size);
}

v_array
__v_map_values (void *mp)
{
  v_map *m = (v_map *) mp;
  if (!m)
    {
      v_array a = { 0, 0, 0, 0, 0, 0 };
      return a;
    }
  v_array a = __v_array_new (0, m->len, m->val_size, 0);
  for (v_int i = 0; i < m->used; i++)
    if (!m->deleted[i])
      __v_array_push (&a, m->vals + i * m->val_size, m->val_size);
  return a;
}

void *
__v_map_clone (void *mp)
{
  v_map *m = (v_map *) mp;
  if (!m)
    return 0;
  v_map *n = (v_map *) __v_map_new (m->key_size, m->val_size,
				    m->key_is_string);
  for (v_int i = 0; i < m->used; i++)
    if (!m->deleted[i])
      {
	void *p = insert_new (n, m->keys + i * m->key_size, m->hashes[i]);
	if (m->val_size)
	  __builtin_memcpy (p, m->vals + i * m->val_size,
			    (size_t) m->val_size);
      }
  return n;
}

/* m.free () of the official builtin module, which is unsafe: releases the
   storage of the map *MP, which becomes empty.  */

void
__v_map_free (void **mp)
{
  v_map *m = (v_map *) *mp;
  if (!m)
    return;
  __v_free (m->keys);
  __v_free (m->vals);
  __v_free (m->deleted);
  __v_free (m->hashes);
  __v_free (m->index);
  __v_free (m);
  *mp = 0;
}

v_int
__v_map_next (void *mp, v_int idx, void **key, void **val)
{
  v_map *m = (v_map *) mp;
  if (!m)
    return -1;
  for (v_int i = idx; i < m->used; i++)
    if (!m->deleted[i])
      {
	*key = m->keys + i * m->key_size;
	*val = m->vals + i * m->val_size;
	return i + 1;
      }
  return -1;
}

void
__v_map_clear (void *mp)
{
  v_map *m = (v_map *) mp;
  if (!m)
    return;
  m->len = 0;
  m->used = 0;
  if (m->index)
    __builtin_memset (m->index, 0, (size_t) m->index_cap * sizeof (v_int));
}

bool
__v_map_eq (void *ap, void *bp, bool (*veq) (const void *, const void *))
{
  v_map *a = (v_map *) ap, *b = (v_map *) bp;
  v_int la = a ? a->len : 0, lb = b ? b->len : 0;
  if (la != lb)
    return false;
  if (la == 0)
    return true;
  for (v_int i = 0; i < a->used; i++)
    {
      if (a->deleted[i])
	continue;
      void *bv = __v_map_get (b, a->keys + i * a->key_size);
      if (!bv)
	return false;
      void *av = a->vals + i * a->val_size;
      if (veq ? !veq (av, bv)
	  : __builtin_memcmp (av, bv, (size_t) a->val_size) != 0)
	return false;
    }
  return true;
}
