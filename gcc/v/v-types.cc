/* v-types.cc -- V semantic types and their GCC representation.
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
#include "stor-layout.h"
#include "fold-const.h"
#include "toplev.h"
#include "v-lower.h"

namespace vfe {

static void check_packed_refs (VType *t, tree rec);

BuiltinTypes bt;

static std::map<std::string, VType *> interned;

static VType *
mk (TypeKind k, const std::string &name, const std::string &cname)
{
  VType *t = new VType ();
  t->kind = k;
  t->name = name;
  t->cname = cname;
  return t;
}

static VType *
mk_int (const char *name, int bits, bool is_signed)
{
  VType *t = mk (TK_INT, name, name);
  t->bits = bits;
  t->is_signed = is_signed;
  return t;
}

void
init_types ()
{
  bt.err = mk (TK_ERROR, "<error>", "error");
  bt.void_ = mk (TK_VOID, "void", "void");
  bt.bool_ = mk (TK_BOOL, "bool", "bool");
  bt.i8 = mk_int ("i8", 8, true);
  bt.i16 = mk_int ("i16", 16, true);
  bt.i32 = mk_int ("i32", 32, true);
  bt.i64 = mk_int ("i64", 64, true);
  bt.i128 = mk_int ("i128", 128, true);
  bt.u8 = mk_int ("u8", 8, false);
  bt.u16 = mk_int ("u16", 16, false);
  bt.u32 = mk_int ("u32", 32, false);
  bt.u64 = mk_int ("u64", 64, false);
  bt.u128 = mk_int ("u128", 128, false);
  bt.int_ = mk_int ("int", POINTER_SIZE, true);
  bt.uint = mk_int ("uint", POINTER_SIZE, false);
  /* isize is a type of its own, of the width of int: the official V
     compiler converts to and from it after rules of its own.  usize
     is uint.  */
  bt.isize = mk_int ("isize", POINTER_SIZE, true);
  bt.rune = mk_int ("rune", 32, false);
  bt.rune->is_rune = true;
  bt.char_ = mk_int ("char", CHAR_TYPE_SIZE, !TYPE_UNSIGNED (char_type_node));
  bt.char_->is_char = true;
  bt.f32 = mk (TK_FLOAT, "f32", "f32");
  bt.f32->bits = 32;
  bt.f64 = mk (TK_FLOAT, "f64", "f64");
  bt.f64->bits = 64;
  bt.int_lit = mk (TK_INT_LIT, "int literal", "int_literal");
  bt.float_lit = mk (TK_FLOAT_LIT, "float literal", "float_literal");
  bt.string = mk (TK_STRING, "string", "string");
  bt.voidptr = mk (TK_VOIDPTR, "voidptr", "voidptr");
  bt.nil = mk (TK_NIL, "nil", "nil");
  bt.none = mk (TK_NONE, "none", "none");
  bt.byteptr = ptr_to (bt.u8);
  bt.charptr = ptr_to (bt.char_);
}

bool
is_error (VType *t)
{
  return t == nullptr || t->kind == TK_ERROR;
}

static VType *
intern (const std::string &key, VType *proto)
{
  auto it = interned.find (key);
  if (it != interned.end ())
    {
      delete proto;
      return it->second;
    }
  interned[key] = proto;
  return proto;
}

static std::string
key_of (VType *t)
{
  char buf[32];
  snprintf (buf, sizeof buf, "%p", (void *) t);
  return buf;
}

/* ---------------------------------------------------------------------
   Names in symbols.  The linker merges what modules generate for types and
   for the instances of generic functions by its name, and those of the
   official compiler are not unique: `[][3]int' and `[3][]int' are both
   Array_int_3 in them, and Box[int] is what a struct Box_int is.  */

/* Append what tells T from all other types to S.  SEEN has the structs whose
   fields S has already.  */

static void
add_identity (VType *t, std::string &s, std::set<VType *> &seen)
{
  if (!t)
    {
      s += "void";
      return;
    }
  auto list = [&] (const std::vector<VType *> &ts) {
    for (VType *x : ts)
      {
	add_identity (x, s, seen);
	s += ",";
      }
  };
  switch (t->kind)
    {
    case TK_PTR:
      s += "&";
      return add_identity (t->elem, s, seen);
    case TK_ARRAY:
      s += "[]";
      return add_identity (t->elem, s, seen);
    case TK_FIXED:
      s += "[" + std::to_string (t->len) + "]";
      return add_identity (t->elem, s, seen);
    case TK_MAP:
      s += "map[";
      add_identity (t->elem, s, seen);
      s += "]";
      return add_identity (t->elem2, s, seen);
    case TK_OPTION:
      s += "?";
      return add_identity (t->elem, s, seen);
    case TK_RESULT:
      s += "!";
      return add_identity (t->elem, s, seen);
    case TK_CHAN:
      s += "chan ";
      return add_identity (t->elem, s, seen);
    case TK_THREAD:
      s += "thread ";
      return add_identity (t->elem, s, seen);
    case TK_SHARED:
      s += "shared ";
      return add_identity (t->elem, s, seen);
    case TK_TUPLE:
      s += "(";
      list (t->elems);
      s += ")";
      return;
    case TK_FN:
      s += "fn(";
      for (size_t i = 0; i < t->params.size (); i++)
	{
	  if (i < t->param_mut.size () && t->param_mut[i])
	    s += "mut ";
	  if (t->variadic && i + 1 == t->params.size ())
	    s += "...";
	  add_identity (t->params[i], s, seen);
	  s += ",";
	}
      s += t->c_variadic ? "C...)" : ")";
      return add_identity (t->ret, s, seen);
    case TK_GENERIC:
      s += "$" + t->name;
      return;
    case TK_STRUCT:
    case TK_ENUM:
    case TK_ALIAS:
    case TK_SUM:
    case TK_IFACE:
      break;
    default:
      s += t->name;
      return;
    }
  if (t->generic_of)
    {
      add_identity (t->generic_of, s, seen);
      s += "[";
      list (t->elems);
      s += "]";
      return;
    }
  if (t->atomic_arg)
    {
      s += "atomic ";
      return add_identity (t->elem, s, seen);
    }
  /* A struct literal without a name is the same wherever it is.  */
  s += (t->is_c ? std::string ("C") : t->mod && t->decl ? t->mod->path
	: std::string ())
       + "." + (!t->ident.empty () ? t->ident
		: t->decl ? t->decl->name : t->cname);
  /* Modules may declare a type of C otherwise, and what is in anonymous
     structs and those of functions depends on where they are.  */
  if ((!t->is_c && t->ident.empty ()) || !seen.insert (t).second)
    return;
  if (t->kind == TK_ALIAS)
    {
      s += "=";
      return add_identity (unalias (t), s, seen);
    }
  if (t->kind != TK_STRUCT)
    return;
  resolve_struct (t);
  s += t->st->is_union ? "|{" : t->st->is_packed ? "-{" : "{";
  for (auto &f : t->st->fields)
    {
      s += f.name + " ";
      add_identity (f.type, s, seen);
      s += ";";
    }
  s += "}";
}

std::string
type_identity (VType *t)
{
  std::string s;
  std::set<VType *> seen;
  add_identity (t, s, seen);
  return s;
}

std::string
symbol_hash (const std::string &text)
{
  unsigned HOST_WIDE_INT h = HOST_WIDE_INT_UC (14695981039346656037);
  for (unsigned char c : text)
    h = (h ^ c) * HOST_WIDE_INT_UC (1099511628211);
  char buf[24];
  /* Names of V have no period.  */
  snprintf (buf, sizeof buf, ".h" HOST_WIDE_INT_PRINT_PADDED_HEX, h);
  return buf;
}

bool
plain_name_p (const std::string &name)
{
  if (name.empty () || !ISLOWER (name[0]) || name.back () == '_')
    return false;
  for (size_t i = 0; i < name.size (); i++)
    if (name[i] == '_' ? name[i + 1] == '_'
	: !ISLOWER (name[i]) && !ISDIGIT (name[i]))
      return false;
  return true;
}

/* Whether NAME starts like the name of a builtin type, or like what stands for
   a reference or for a type argument of a name that C has.  */

static bool
starts_as_type_p (const std::string &name)
{
  size_t n = name.find ('_');
  std::string w = name.substr (0, n);
  return (n != std::string::npos && w == "v") || w == "ptr" || w == "nil"
	 || primitive_type (w);
}

bool
plain_module_p (Module *m)
{
  if (!m || m->cprefix.empty ())
    return true;
  size_t i = 0;
  for (;;)
    {
      size_t dot = m->path.find ('.', i);
      std::string part = m->path.substr (i, dot == std::string::npos
					    ? dot : dot - i);
      if (!plain_name_p (part) || (i == 0 && starts_as_type_p (part)))
	return false;
      if (dot == std::string::npos)
	return true;
      i = dot + 1;
    }
}

bool
plain_type_p (VType *t)
{
  switch (t->kind)
    {
    case TK_BOOL: case TK_INT: case TK_FLOAT: case TK_STRING:
    case TK_VOIDPTR:
      return true;
    case TK_PTR: case TK_ARRAY:
      return plain_type_p (t->elem);
    case TK_MAP:
      return plain_type_p (t->elem) && plain_type_p (t->elem2);
    case TK_STRUCT: case TK_ENUM: case TK_ALIAS: case TK_SUM: case TK_IFACE:
      break;
    default:
      return false;
    }
  if (t->generic_of)
    {
      for (VType *a : t->elems)
	if (!plain_type_p (a))
	  return false;
      return plain_type_p (t->generic_of);
    }
  if (t->is_c || !t->ident.empty () || !t->decl || !plain_module_p (t->mod))
    return false;
  const std::string &n = t->decl->name;
  for (char c : n)
    if (!ISALNUM (c))
      return false;
  return !n.empty () && ISUPPER (n[0]);
}

std::string
type_symbol (VType *t)
{
  std::string s;
  for (char c : t->cname)
    s += ISALNUM (c) || c == '_' ? c : '_';
  /* A scalar or a declared type that has no `_' is told by its name.  */
  bool own = plain_type_p (t) && !t->generic_of && t->kind != TK_PTR
	     && t->kind != TK_ARRAY && t->kind != TK_MAP;
  return own ? s : s + symbol_hash (type_identity (t));
}

VType *
ptr_to (VType *t)
{
  VType *p = mk (TK_PTR, "&" + t->name, t->cname + "_ptr");
  p->elem = t;
  return intern ("P" + key_of (t), p);
}

VType *
array_of (VType *t)
{
  VType *p = mk (TK_ARRAY, "[]" + t->name, "Array_" + t->cname);
  p->elem = t;
  return intern ("A" + key_of (t), p);
}

VType *
fixed_of (VType *t, long long len)
{
  std::string ls = std::to_string (len);
  VType *p = mk (TK_FIXED, "[" + ls + "]" + t->name,
		 "Array_fixed_" + t->cname + "_" + ls);
  p->elem = t;
  p->len = len;
  return intern ("F" + ls + key_of (t), p);
}

VType *
map_of (VType *k, VType *v)
{
  VType *p = mk (TK_MAP, "map[" + k->name + "]" + v->name,
		 "Map_" + k->cname + "_" + v->cname);
  p->elem = k;
  p->elem2 = v;
  return intern ("M" + key_of (k) + key_of (v), p);
}

VType *
option_of (VType *t)
{
  VType *p = mk (TK_OPTION, "?" + (t->kind == TK_VOID ? "" : t->name),
		 "_option_" + t->cname);
  p->elem = t;
  return intern ("O" + key_of (t), p);
}

VType *
result_of (VType *t)
{
  VType *p = mk (TK_RESULT, "!" + (t->kind == TK_VOID ? "" : t->name),
		 "_result_" + t->cname);
  p->elem = t;
  return intern ("R" + key_of (t), p);
}

VType *
chan_of (VType *t)
{
  VType *p = mk (TK_CHAN, "chan " + t->name, "chan_" + t->cname);
  p->elem = t;
  return intern ("C" + key_of (t), p);
}

VType *
thread_of (VType *t)
{
  VType *p = mk (TK_THREAD,
		 t->kind == TK_VOID ? std::string ("thread")
				    : "thread " + t->name,
		 "thread_" + t->cname);
  p->elem = t;
  return intern ("T" + key_of (t), p);
}

VType *
shared_of (VType *t)
{
  VType *p = mk (TK_SHARED, "shared " + t->name, "shared_" + t->cname);
  p->elem = t;
  return intern ("S" + key_of (t), p);
}

VType *
tuple_of (const std::vector<VType *> &elems)
{
  std::string name = "(";
  std::string cname = "multi_return";
  std::string key = "U";
  for (size_t i = 0; i < elems.size (); i++)
    {
      if (i)
	name += ", ";
      name += elems[i]->name;
      cname += "_" + elems[i]->cname;
      key += key_of (elems[i]) + ",";
    }
  name += ")";
  VType *p = mk (TK_TUPLE, name, cname);
  p->elems = elems;
  return intern (key, p);
}

VType *
fn_type (const std::vector<VType *> &params, const std::vector<bool> &muts,
	 VType *ret, bool variadic, bool c_variadic)
{
  std::string name = "fn (";
  std::string cname = "fn";
  std::string key = "N";
  for (size_t i = 0; i < params.size (); i++)
    {
      bool m = i < muts.size () && muts[i];
      if (i)
	name += ", ";
      if (m)
	name += "mut ";
      if (variadic && i + 1 == params.size ())
	name += "..." + (params[i]->elem ? params[i]->elem->name
			 : params[i]->name);
      /* As with the official compiler, the name of a reference parameter
	 drops one `&`: `fn (Note, f32) f32` for `fn (&Note, f32) f32`.  */
      else if (params[i]->kind == TK_PTR && params[i]->elem && !m)
	name += params[i]->elem->name;
      else
	name += params[i]->name;
      cname += "_" + params[i]->cname + (m ? "_mut" : "");
      key += key_of (params[i]) + (m ? "m," : ",");
    }
  name += ")";
  if (ret && ret->kind != TK_VOID)
    {
      name += " " + ret->name;
      cname += "_ret_" + ret->cname;
    }
  key += "->" + key_of (ret ? ret : bt.void_);
  key += variadic ? "v" : "";
  key += c_variadic ? "c" : "";
  VType *p = mk (TK_FN, name, cname);
  p->params = params;
  p->param_mut = muts;
  p->param_mut.resize (params.size (), false);
  p->ret = ret ? ret : bt.void_;
  p->variadic = variadic;
  p->c_variadic = c_variadic;
  return intern (key, p);
}

VType *
generic_param_type (const std::string &name)
{
  VType *p = mk (TK_GENERIC, name, name);
  return intern ("G" + name, p);
}

VType *
unalias (VType *t)
{
  while (t && t->kind == TK_ALIAS)
    {
      if (!t->elem)
	resolve_alias (t);
      if (!t->elem)
	break;
      t = t->elem;
    }
  return t;
}

bool
is_integer (VType *t)
{
  t = unalias (t);
  return t && (t->kind == TK_INT || t->kind == TK_INT_LIT);
}

bool
is_float (VType *t)
{
  t = unalias (t);
  return t && (t->kind == TK_FLOAT || t->kind == TK_FLOAT_LIT);
}

bool
is_numeric (VType *t)
{
  return is_integer (t) || is_float (t);
}

bool
is_pointer (VType *t)
{
  t = unalias (t);
  return t && (t->kind == TK_PTR || t->kind == TK_VOIDPTR
	       || t->kind == TK_NIL);
}

bool
is_ptr_like (VType *t)
{
  t = unalias (t);
  return t && (t->kind == TK_PTR || t->kind == TK_VOIDPTR
	       || t->kind == TK_NIL || t->kind == TK_FN
	       || t->kind == TK_CHAN || t->kind == TK_MAP
	       || t->kind == TK_THREAD);
}

bool
type_has_generic (VType *t)
{
  if (!t)
    return false;
  switch (t->kind)
    {
    case TK_GENERIC:
      return true;
    case TK_PTR: case TK_ARRAY: case TK_FIXED: case TK_OPTION:
    case TK_RESULT: case TK_CHAN: case TK_THREAD: case TK_SHARED:
      return type_has_generic (t->elem);
    case TK_MAP:
      return type_has_generic (t->elem) || type_has_generic (t->elem2);
    case TK_FN:
      for (auto *p : t->params)
	if (type_has_generic (p))
	  return true;
      return type_has_generic (t->ret);
    case TK_TUPLE:
      for (auto *p : t->elems)
	if (type_has_generic (p))
	  return true;
      return false;
    case TK_STRUCT: case TK_SUM: case TK_IFACE: case TK_ALIAS:
      if (t->is_generic_template)
	return true;
      if (t->generic_of)
	for (auto *p : t->elems)
	  if (type_has_generic (p))
	    return true;
      return false;
    default:
      return false;
    }
}

std::string
type_name (VType *t)
{
  return t ? t->name : std::string ("void");
}

/* Substitute generic parameters in T.  */

VType *
substitute (VType *t, const std::map<std::string, VType *> &subst)
{
  if (!t || subst.empty ())
    return t;
  switch (t->kind)
    {
    case TK_GENERIC:
      {
	auto it = subst.find (t->name);
	return it != subst.end () ? it->second : t;
      }
    case TK_PTR:
      return ptr_to (substitute (t->elem, subst));
    case TK_ARRAY:
      return array_of (substitute (t->elem, subst));
    case TK_FIXED:
      return fixed_of (substitute (t->elem, subst), t->len);
    case TK_MAP:
      return map_of (substitute (t->elem, subst),
		     substitute (t->elem2, subst));
    case TK_OPTION:
      return option_of (substitute (t->elem, subst));
    case TK_RESULT:
      return result_of (substitute (t->elem, subst));
    case TK_CHAN:
      return chan_of (substitute (t->elem, subst));
    case TK_THREAD:
      return thread_of (substitute (t->elem, subst));
    case TK_SHARED:
      return shared_of (substitute (t->elem, subst));
    case TK_TUPLE:
      {
	std::vector<VType *> e;
	for (auto *x : t->elems)
	  e.push_back (substitute (x, subst));
	return tuple_of (e);
      }
    case TK_FN:
      {
	std::vector<VType *> p;
	for (auto *x : t->params)
	  p.push_back (substitute (x, subst));
	return fn_type (p, t->param_mut, substitute (t->ret, subst),
			t->variadic, t->c_variadic);
      }
    case TK_STRUCT: case TK_SUM: case TK_IFACE: case TK_ALIAS:
      if (t->is_generic_template)
	{
	  std::vector<VType *> args;
	  for (auto &gp : t->generic_params)
	    {
	      auto it = subst.find (gp);
	      args.push_back (it != subst.end () ? it->second
			      : generic_param_type (gp));
	    }
	  return instantiate_struct (t, args, UNKNOWN_LOCATION);
	}
      if (t->generic_of)
	{
	  std::vector<VType *> args;
	  bool changed = false;
	  for (auto *x : t->elems)
	    {
	      VType *y = substitute (x, subst);
	      changed |= y != x;
	      args.push_back (y);
	    }
	  if (changed)
	    return instantiate_struct (t->generic_of, args, UNKNOWN_LOCATION);
	}
      return t;
    default:
      return t;
    }
}

/* ---------------------------------------------------------------------
   GCC types.  */

static tree string_type_node_v;
static tree array_type_node_v;
static tree iface_type_node_v;
static tree mut_opt_type_node_v;

static tree
make_field (const char *name, tree type, tree context)
{
  tree f = build_decl (BUILTINS_LOCATION, FIELD_DECL,
		       name ? get_identifier (name) : NULL_TREE, type);
  DECL_CONTEXT (f) = context;
  return f;
}

/* Allocations are aligned to 16 bytes, and so are the elements of arrays,
   maps and channels, the arguments of threads and what closures capture.
   Where @[aligned] asks for more, variables, fields and objects on the heap of
   their own get it, but code must not rely on it, as a reference may be one
   to any of the others: the GCC type of such a struct has that alignment at
   most, and its size is a multiple of what it asks for.  This is what each
   asks for, in bytes.  */

static const unsigned max_assumed_align = 128;
static std::map<tree, unsigned HOST_WIDE_INT> wanted_aligns;

/* The alignment in bytes that values of TYPE should have.  */

unsigned HOST_WIDE_INT
wanted_align (tree type)
{
  tree t = type;
  while (TREE_CODE (t) == ARRAY_TYPE)
    t = TREE_TYPE (t);
  auto it = wanted_aligns.find (TYPE_MAIN_VARIANT (t));
  unsigned HOST_WIDE_INT a = TYPE_ALIGN_UNIT (type);
  return it != wanted_aligns.end () && it->second > a ? it->second : a;
}

/* Give the variable or field DECL the alignment that its type asks for.  */

void
align_decl (tree decl)
{
  unsigned HOST_WIDE_INT a = wanted_align (TREE_TYPE (decl));
  if (a > TYPE_ALIGN_UNIT (TREE_TYPE (decl)))
    {
      SET_DECL_ALIGN (decl, a * BITS_PER_UNIT);
      DECL_USER_ALIGN (decl) = 1;
    }
}

/* Lay out the record or union REC, named NAME, of FIELDS, each aligned as its
   type asks for unless REC is packed.  C_ABI says that REC is a struct of C
   code, which goes by the alignment of its own structs (see
   wanted_align).  */

/* Whether SIZE, in bits, is that of an object that can be: the size of a larger
   one, and the offsets into it, would wrap around.  */

static bool
size_ok (const widest_int &size)
{
  return size <= (wi::to_widest (TYPE_MAX_VALUE (ptrdiff_type_node))
		  * BITS_PER_UNIT);
}

static bool
size_ok (tree type)
{
  return !TYPE_P (type) || !TYPE_SIZE (type)
	 || TREE_CODE (TYPE_SIZE (type)) != INTEGER_CST
	 || size_ok (wi::to_widest (TYPE_SIZE (type)));
}

/* Lays REC out with FIELDS.  OF is the V type that it is for, which messages
   call by its name, or null.  */

static void
finish_record (tree rec, std::vector<tree> &fields, const std::string &name,
	       bool c_abi = false, const VType *of = nullptr)
{
  /* Types that hold each other were reported and broken up before, and what
     a reference is to does not get here.  */
  for (tree f : fields)
    if (!COMPLETE_TYPE_P (TREE_TYPE (f)) && !seen_error ())
      fatal_error (input_location, "internal V compiler error: the layout of "
		   "%qs needs one that is not known yet", name.c_str ());
  if (!TYPE_PACKED (rec))
    for (tree f : fields)
      align_decl (f);
  tree chain = NULL_TREE;
  for (auto it = fields.rbegin (); it != fields.rend (); ++it)
    {
      DECL_CHAIN (*it) = chain;
      chain = *it;
    }
  for (tree v = TYPE_MAIN_VARIANT (rec); v; v = TYPE_NEXT_VARIANT (v))
    TYPE_FIELDS (v) = chain;
  if (!name.empty () && TYPE_NAME (rec) == NULL_TREE)
    {
      tree td = build_decl (BUILTINS_LOCATION, TYPE_DECL,
			    get_identifier (name.c_str ()), rec);
      TYPE_NAME (rec) = td;
      TYPE_STUB_DECL (rec) = td;
      DECL_ARTIFICIAL (td) = 1;
      DECL_CONTEXT (td) = translation_unit_decl ();
    }
  layout_type (rec);
  widest_int sum = 0;
  bool each_ok = true;
  /* Not of what earlier errors left without a type.  */
  for (tree f : fields)
    if (tree s = TYPE_P (TREE_TYPE (f)) ? TYPE_SIZE (TREE_TYPE (f)) : NULL_TREE)
      if (TREE_CODE (s) == INTEGER_CST && TREE_CODE (rec) == RECORD_TYPE)
	{
	  sum += wi::to_widest (s);
	  each_ok &= size_ok (TREE_TYPE (f));
	}
  /* Not again for what holds a type that is too large itself.  */
  if (each_ok && (!size_ok (sum) || !size_ok (rec)))
    error_at (of && of->decl ? of->decl->loc : input_location,
	      "type %qs is too large",
	      (of ? of->name : name).c_str ());
  if (!c_abi && TYPE_ALIGN (rec) > max_assumed_align)
    {
      tree v = TYPE_MAIN_VARIANT (rec);
      wanted_aligns[v] = TYPE_ALIGN_UNIT (rec);
      for (; v; v = TYPE_NEXT_VARIANT (v))
	SET_TYPE_ALIGN (v, max_assumed_align);
    }
}

static tree
v_int_gtype ()
{
  return gcc_type (bt.int_);
}

tree
gcc_string_type ()
{
  if (!string_type_node_v)
    {
      tree rec = make_node (RECORD_TYPE);
      std::vector<tree> f;
      f.push_back (make_field ("str",
			       build_pointer_type (unsigned_char_type_node),
			       rec));
      f.push_back (make_field ("len", v_int_gtype (), rec));
      f.push_back (make_field ("is_lit", v_int_gtype (), rec));
      finish_record (rec, f, "string");
      string_type_node_v = rec;
    }
  return string_type_node_v;
}

tree
gcc_array_type ()
{
  if (!array_type_node_v)
    {
      tree rec = make_node (RECORD_TYPE);
      std::vector<tree> f;
      f.push_back (make_field ("data", ptr_type_node, rec));
      f.push_back (make_field ("offset", v_int_gtype (), rec));
      f.push_back (make_field ("len", v_int_gtype (), rec));
      f.push_back (make_field ("cap", v_int_gtype (), rec));
      f.push_back (make_field ("flags", v_int_gtype (), rec));
      f.push_back (make_field ("element_size", v_int_gtype (), rec));
      finish_record (rec, f, "array");
      array_type_node_v = rec;
    }
  return array_type_node_v;
}

tree
gcc_iface_type ()
{
  if (!iface_type_node_v)
    {
      tree rec = make_node (RECORD_TYPE);
      std::vector<tree> f;
      f.push_back (make_field ("_object", ptr_type_node, rec));
      f.push_back (make_field ("_itab", ptr_type_node, rec));
      finish_record (rec, f, "__v_iface");
      iface_type_node_v = rec;
    }
  return iface_type_node_v;
}

/* What a `mut a ?T` parameter points to.  As with the official compiler,
   it is an option of a reference to a value of the caller: VALUE, null for
   none.  HOME is the option of the caller that holds the value, if one
   does, which gets the new option if the function assigns one to the
   parameter, after the call, or with NOW, where nothing waits for the
   call, at once.  */

tree
gcc_mut_opt_type ()
{
  if (!mut_opt_type_node_v)
    {
      tree rec = make_node (RECORD_TYPE);
      std::vector<tree> f;
      f.push_back (make_field ("value", ptr_type_node, rec));
      f.push_back (make_field ("home", ptr_type_node, rec));
      f.push_back (make_field ("now", boolean_type_node, rec));
      finish_record (rec, f, "__v_mut_opt");
      mut_opt_type_node_v = rec;
    }
  return mut_opt_type_node_v;
}

static tree
gcc_int_type (VType *t)
{
  if (t->is_char)
    return char_type_node;
  bool u = !t->is_signed;
  switch (t->bits)
    {
    case 8:
      return u ? unsigned_char_type_node : signed_char_type_node;
    case 16:
      return u ? short_unsigned_type_node : short_integer_type_node;
    case 32:
      return u ? unsigned_type_node : integer_type_node;
    case 64:
      if (LONG_TYPE_SIZE == 64)
	return u ? long_unsigned_type_node : long_integer_type_node;
      return u ? long_long_unsigned_type_node : long_long_integer_type_node;
    case 128:
      for (int i = 0; i < NUM_INT_N_ENTS; i++)
	if (int_n_enabled_p[i] && int_n_data[i].bitsize == 128)
	  return u ? int_n_trees[i].unsigned_type : int_n_trees[i].signed_type;
      return build_nonstandard_integer_type (128, u);
    default:
      return build_nonstandard_integer_type (t->bits, u);
    }
}

static tree gcc_type_referred_to (VType *t);

/* Within gcc_type, or with gcc_type_depth raised.  */

static tree
build_fn_gtype (VType *t)
{
  tree args = NULL_TREE;
  for (size_t i = t->params.size (); i-- > 0;)
    {
      tree pt = gcc_type_referred_to (t->params[i]);
      if (t->param_mut[i])
	pt = build_pointer_type (pt);
      args = tree_cons (NULL_TREE, pt, args);
    }
  tree ret = gcc_type_referred_to (t->ret);
  if (t->c_variadic)
    return build_function_type (ret, args);
  return build_function_type (ret, chainon (args, void_list_node));
}

static int gcc_type_depth;
static void lay_out_pending_types ();
static tree gcc_type_1 (VType *t);

tree
gcc_fn_type (VType *t)
{
  gcc_type_depth++;
  tree r = build_fn_gtype (t);
  if (--gcc_type_depth == 0)
    lay_out_pending_types ();
  return r;
}

tree
option_state_field (tree opt_type)
{
  return TYPE_FIELDS (opt_type);
}

tree
option_value_field (tree opt_type)
{
  for (tree f = TYPE_FIELDS (opt_type); f; f = DECL_CHAIN (f))
    if (DECL_NAME (f) && strcmp (IDENTIFIER_POINTER (DECL_NAME (f)),
				 "data") == 0)
      return f;
  return NULL_TREE;
}

tree
result_err_field (tree res_type)
{
  for (tree f = TYPE_FIELDS (res_type); f; f = DECL_CHAIN (f))
    if (DECL_NAME (f) && strcmp (IDENTIFIER_POINTER (DECL_NAME (f)),
				 "err") == 0)
      return f;
  return NULL_TREE;
}

static bool
is_void (VType *t)
{
  return !t || t->kind == TK_VOID;
}

/* By-value storage: the types whose storage a value of T holds, through
   its fields, variants, elements and payloads.  References, dynamic
   arrays, maps and the like break a cycle of storage; fixed arrays,
   options and tuples do not.  */

struct LayoutEdge
{
  VType *to;
  FieldInfo *field;		/* The field of a struct, or null.  */
  VType *owner;
};

static void
layout_edges (VType *u, std::vector<LayoutEdge> &out)
{
  switch (u->kind)
    {
    case TK_STRUCT:
      if (u->is_c || !u->st)
	return;
      resolve_struct (u);
      for (auto &f : u->st->fields)
	out.push_back ({ f.type, &f, u });
      return;
    case TK_SUM:
      for (VType *v : sum_variants (u))
	out.push_back ({ v, nullptr, u });
      return;
    case TK_FIXED: case TK_OPTION: case TK_RESULT:
      out.push_back ({ u->elem, nullptr, u });
      return;
    case TK_TUPLE:
      for (VType *e : u->elems)
	out.push_back ({ e, nullptr, u });
      return;
    default:
      return;
    }
}

/* The C struct whose storage a value of T holds and whose layout is not
   known, as no C header gives it: one that the program does not declare, or
   without its fields.  Null without one.  */

static VType *
c_struct_without_layout (VType *t, int depth = 0)
{
  VType *u = t ? unalias (t) : nullptr;
  if (!u || depth > 8)
    return nullptr;
  switch (u->kind)
    {
    case TK_STRUCT:
      if (!u->is_c || !u->st)
	return nullptr;
      if (!u->decl)
	return u;
      if (static_cast<StructDecl *> (u->decl)->fields.empty ())
	return find_attr (u->decl->attrs, "size") ? nullptr : u;
      resolve_struct (u);
      for (auto &f : u->st->fields)
	if (VType *c = c_struct_without_layout (f.type, depth + 1))
	  return c;
      return nullptr;
    case TK_FIXED: case TK_OPTION: case TK_RESULT: case TK_ARRAY:
      return c_struct_without_layout (u->elem, depth + 1);
    default:
      return nullptr;
    }
}

/* Whether a value of T would hold a C struct whose layout is not known,
   which the code at LOC then cannot have: an error, once for each place.  */

bool
unknown_c_layout (VType *t, location_t loc)
{
  VType *c = c_struct_without_layout (t);
  if (!c)
    return false;
  static std::set<std::pair<location_t, VType *> > reported;
  if (!reported.insert (std::make_pair (loc, c)).second)
    return true;
  if (c->decl)
    error_at (loc, "%qs is declared without fields, so that only references "
		   "to it can be used, as no C header gives its size",
	      c->name.c_str ());
  else
    error_at (loc, "unknown type %qs; declare it with its fields, as no C "
		   "header gives them", c->name.c_str ());
  return true;
}

static std::set<VType *> layout_checked;

static bool
find_layout_cycle (VType *t, std::vector<VType *> &stack,
		   std::vector<LayoutEdge> &path, size_t *start)
{
  VType *u = t ? unalias (t) : nullptr;
  if (!u || is_error (u) || layout_checked.count (u))
    return false;
  for (size_t i = 0; i < stack.size (); i++)
    if (stack[i] == u)
      {
	*start = i;
	return true;
      }
  stack.push_back (u);
  std::vector<LayoutEdge> edges;
  layout_edges (u, edges);
  for (auto &e : edges)
    {
      path.push_back (e);
      if (find_layout_cycle (e.to, stack, path, start))
	return true;
      path.pop_back ();
    }
  stack.pop_back ();
  layout_checked.insert (u);
  return false;
}

/* Report the cycles of storage that T is part of, which no layout can
   hold, and break them, by making the field that closes one a reference,
   so that what follows the errors does not lay out without end.  The
   official V compiler reports those of sum types the same way.  */

static void
check_layout_cycles (VType *t)
{
  for (int tries = 0; tries < 16; tries++)
    {
      std::vector<VType *> stack;
      std::vector<LayoutEdge> path;
      size_t start = 0;
      if (!find_layout_cycle (t, stack, path, &start))
	return;
      std::vector<VType *> cyc (stack.begin () + start, stack.end ());
      std::vector<LayoutEdge> edges (path.begin () + start, path.end ());
      /* The cycle as the official compiler shows it: from its sum type,
	 if it has one.  */
      size_t root = 0;
      for (size_t i = 0; i < cyc.size (); i++)
	if (cyc[i]->kind == TK_SUM)
	  {
	    root = i;
	    break;
	  }
      std::string chain;
      for (size_t i = 0; i <= cyc.size (); i++)
	chain += (i ? " -> " : "") + cyc[(root + i) % cyc.size ()]->name;
      const LayoutEdge *closing = nullptr;
      for (size_t i = 0; i < edges.size (); i++)
	{
	  const LayoutEdge &e = edges[(root + edges.size () - 1 - i)
				      % edges.size ()];
	  if (e.field)
	    {
	      closing = &e;
	      break;
	    }
	}
      VType *r = cyc[root];
      const char *what = r->kind == TK_SUM ? "sum type" : "struct";
      if (closing)
	{
	  error_at (closing->field->loc, "%s %<%s%> cannot be defined "
		    "recursively: field %<%s.%s%> closes the cycle; inline "
		    "cycle: %<%s%>; use %<&%s%> or %<[]%s%> to break the cycle",
		    what, r->name.c_str (), closing->owner->name.c_str (),
		    closing->field->name.c_str (), chain.c_str (),
		    r->name.c_str (), r->name.c_str ());
	  closing->field->type = ptr_to (closing->field->type);
	}
      else
	{
	  error ("%s %<%s%> cannot be defined recursively: inline cycle: "
		 "%<%s%>", what, r->name.c_str (), chain.c_str ());
	  /* Nothing to break: give up on the types of the cycle.  */
	  for (VType *c : cyc)
	    layout_checked.insert (c);
	  if (r->kind == TK_SUM)
	    r->elems.clear ();
	  return;
	}
    }
}

/* The types that others only refer to, through pointers and function types:
   they are laid out once the outermost type that is being made, or the
   outermost struct that is being laid out, is done, as they may hold it.  */

static std::vector<VType *> pending_types;

/* The array types made of a struct that was not laid out yet, as the
   parameter of a function type that a field of the struct has: they are
   laid out with the struct.  */

static std::vector<std::pair<tree, VType *> > incomplete_arrays;

/* Report the fixed array T if it is too large.  */

static void
check_array_size (VType *t)
{
  tree et = gcc_type (t->elem);
  tree s = TYPE_P (et) ? TYPE_SIZE (et) : NULL_TREE;
  if (s && TREE_CODE (s) == INTEGER_CST && size_ok (et)
      && !size_ok (wi::to_widest (s) * t->len))
    error_at (input_location, "type %qs is too large", t->name.c_str ());
}

static void
lay_out_incomplete_arrays ()
{
  bool changed = true;
  while (changed)
    {
      changed = false;
      for (size_t i = 0; i < incomplete_arrays.size ();)
	{
	  tree a = incomplete_arrays[i].first;
	  VType *t = incomplete_arrays[i].second;
	  if (!COMPLETE_TYPE_P (TREE_TYPE (a)))
	    {
	      i++;
	      continue;
	    }
	  layout_type (a);
	  for (tree v = TYPE_MAIN_VARIANT (a); v; v = TYPE_NEXT_VARIANT (v))
	    if (v != a)
	      {
		TYPE_SIZE (v) = TYPE_SIZE (a);
		TYPE_SIZE_UNIT (v) = TYPE_SIZE_UNIT (a);
		SET_TYPE_MODE (v, TYPE_MODE (a));
		SET_TYPE_ALIGN (v, TYPE_ALIGN (a));
	      }
	  incomplete_arrays.erase (incomplete_arrays.begin () + i);
	  check_array_size (t);
	  changed = true;
	}
    }
}

static void
lay_out_pending_types ()
{
  while (!pending_types.empty ())
    {
      VType *s = pending_types.back ();
      pending_types.pop_back ();
      if (s->kind == TK_STRUCT)
	complete_struct (s);
      else if (s->kind == TK_SHARED)
	gcc_type_1 (s);
      else
	gcc_type (s);
    }
}

/* Name the record REC of the struct T, early so that references to it
   print nicely.  */

static void
name_struct_record (tree rec, VType *t)
{
  tree td = build_decl (BUILTINS_LOCATION, TYPE_DECL,
			get_identifier (t->cname.c_str ()), rec);
  TYPE_NAME (rec) = td;
  TYPE_STUB_DECL (rec) = td;
  DECL_ARTIFICIAL (td) = 1;
  DECL_CONTEXT (td) = translation_unit_decl ();
}

static tree fixed_array_gtype (tree et, long long len);

tree
gcc_type (VType *t)
{
  /* A shared value is a reference itself, to what lay_out_pending_types lays
     out.  */
  if (t && t->gtype && (!t->shell || t->kind == TK_SHARED)
      && (t->kind != TK_FIXED || COMPLETE_TYPE_P (t->gtype)))
    return t->gtype;
  gcc_type_depth++;
  tree r;
  if (t && t->kind == TK_FIXED && t->gtype)
    {
      /* An array that was only referred to so far.  */
      gcc_type (t->elem);
      r = t->gtype;
    }
  else
    r = gcc_type_1 (t);
  if (!incomplete_arrays.empty ())
    lay_out_incomplete_arrays ();
  if (--gcc_type_depth == 0)
    lay_out_pending_types ();
  return r;
}

/* The type that gcc_type gives for T, of which only a reference, or the type
   of a function, is made: a type that holds others needs no layout for that,
   and gets it later, as that which is being laid out may be among them.  */

static tree
gcc_type_referred_to (VType *t)
{
  if (!t || t->kind == TK_VOID)
    return gcc_type (t);
  VType *u = unalias (t);
  if (u->gtype)
    return u->gtype;
  switch (u->kind)
    {
    case TK_STRUCT:
      resolve_struct (u);
      u->gtype = make_node (u->st && u->st->is_union ? UNION_TYPE
			    : RECORD_TYPE);
      name_struct_record (u->gtype, u);
      break;
    case TK_SUM: case TK_OPTION: case TK_RESULT: case TK_TUPLE:
      u->gtype = make_node (RECORD_TYPE);
      break;
    case TK_FIXED:
      {
	tree et = gcc_type_referred_to (u->elem);
	if (COMPLETE_TYPE_P (et))
	  return gcc_type (u);
	u->gtype = fixed_array_gtype (et, u->len);
	incomplete_arrays.push_back (std::make_pair (u->gtype, u));
	return u->gtype;
      }
    default:
      return gcc_type (u);
    }
  u->shell = true;
  pending_types.push_back (u);
  return u->gtype;
}

/* The record that T, a type that holds others, is laid out as: that which
   gcc_type_referred_to made, if any.  */

static tree
record_to_lay_out (VType *t)
{
  if (!t->shell)
    t->gtype = make_node (RECORD_TYPE);
  t->shell = false;
  return t->gtype;
}

/* The array type of LEN elements of type ET.  */

static tree
fixed_array_gtype (tree et, long long len)
{
  if (len > 0)
    return build_array_type_nelts (et, len);
  /* Zero-length arrays.  */
  return build_array_type (et, build_range_type (sizetype, size_zero_node,
						 size_int (-1)));
}

static tree
gcc_type_1 (VType *t)
{
  if (!t)
    return void_type_node;
  if (t->gtype && !t->shell)
    return t->gtype;
  tree r = NULL_TREE;
  switch (t->kind)
    {
    case TK_ERROR:
      return error_mark_node;
    case TK_VOID:
      r = void_type_node;
      break;
    case TK_BOOL:
      r = boolean_type_node;
      break;
    case TK_INT:
      r = gcc_int_type (t);
      break;
    case TK_INT_LIT:
      r = gcc_type (bt.int_);
      break;
    case TK_FLOAT:
      r = t->bits == 32 ? float_type_node : double_type_node;
      break;
    case TK_FLOAT_LIT:
      r = double_type_node;
      break;
    case TK_STRING:
      r = gcc_string_type ();
      break;
    case TK_VOIDPTR:
    case TK_NIL:
    case TK_MAP:
    case TK_CHAN:
    case TK_THREAD:
      r = ptr_type_node;
      break;
    case TK_NONE:
      r = ptr_type_node;
      break;
    case TK_PTR:
      {
	VType *e = t->elem;
	VType *ue = e->kind == TK_VOID ? e : unalias (e);
	if (ue->kind == TK_VOID)
	  r = ptr_type_node;
	else
	  r = build_pointer_type (gcc_type_referred_to (e));
	break;
      }
    case TK_ARRAY:
      r = gcc_array_type ();
      break;
    case TK_FIXED:
      {
	r = fixed_array_gtype (gcc_type (t->elem), t->len);
	if (!COMPLETE_TYPE_P (r))
	  incomplete_arrays.push_back (std::make_pair (r, t));
	else
	  check_array_size (t);
	break;
      }
    case TK_ALIAS:
      resolve_alias (t);
      r = t->elem ? gcc_type (t->elem) : error_mark_node;
      break;
    case TK_ENUM:
      resolve_enum (t);
      r = gcc_type (t->en->base ? t->en->base : bt.int_);
      break;
    case TK_STRUCT:
      complete_struct (t);
      return t->gtype;
    case TK_SUM:
      {
	check_layout_cycles (t);
	if (t->gtype && !t->shell)
	  return t->gtype;
	tree rec = record_to_lay_out (t);
	tree u = make_node (UNION_TYPE);
	std::vector<tree> uf;
	const std::vector<VType *> &vs = sum_variants (t);
	for (size_t i = 0; i < vs.size (); i++)
	  {
	    if (!vs[i] || is_void (vs[i]))
	      continue;
	    char nm[32];
	    snprintf (nm, sizeof nm, "_v%u", (unsigned) i);
	    uf.push_back (make_field (nm, gcc_type (vs[i]), u));
	  }
	if (uf.empty ())
	  uf.push_back (make_field ("_dummy", unsigned_char_type_node, u));
	finish_record (u, uf, t->cname + "_payload", false, t);
	std::vector<tree> f;
	f.push_back (make_field ("_typ", unsigned_type_node, rec));
	f.push_back (make_field ("_u", u, rec));
	finish_record (rec, f, t->cname, false, t);
	return rec;
      }
    case TK_IFACE:
      r = gcc_iface_type ();
      break;
    case TK_OPTION:
    case TK_RESULT:
      {
	tree rec = record_to_lay_out (t);
	std::vector<tree> f;
	f.push_back (make_field ("state", unsigned_char_type_node, rec));
	if (t->kind == TK_RESULT)
	  f.push_back (make_field ("err", gcc_iface_type (), rec));
	if (!is_void (t->elem))
	  f.push_back (make_field ("data", gcc_type (t->elem), rec));
	finish_record (rec, f, t->cname, false, t);
	return rec;
      }
    case TK_FN:
      r = build_pointer_type (build_fn_gtype (t));
      break;
    case TK_TUPLE:
      {
	tree rec = record_to_lay_out (t);
	std::vector<tree> f;
	for (size_t i = 0; i < t->elems.size (); i++)
	  {
	    char nm[32];
	    snprintf (nm, sizeof nm, "arg%u", (unsigned) i);
	    f.push_back (make_field (nm, gcc_type (t->elems[i]), rec));
	  }
	finish_record (rec, f, t->cname, false, t);
	return rec;
      }
    case TK_SHARED:
      {
	/* A reference to the value with its lock, which is laid out later as
	   what other references are to is.  */
	if (!t->shell)
	  {
	    t->gtype = build_pointer_type (make_node (RECORD_TYPE));
	    t->shell = true;
	    pending_types.push_back (t);
	    return t->gtype;
	  }
	t->shell = false;
	tree rec = TREE_TYPE (t->gtype);
	std::vector<tree> f;
	f.push_back (make_field ("mtx", ptr_type_node, rec));
	f.push_back (make_field ("val", gcc_type (t->elem), rec));
	finish_record (rec, f, t->cname, false, t);
	return t->gtype;
      }
    case TK_GENERIC:
      error ("internal V compiler error: unsubstituted generic type %qs",
	     t->name.c_str ());
      return error_mark_node;
    }
  t->gtype = r;
  return r;
}

/* Lay out the fields of struct T.  */

void
complete_struct (VType *t)
{
  if (t->laying_out || (t->gtype && !t->shell))
    return;
  check_layout_cycles (t);
  if (t->gtype && !t->shell)
    return;
  resolve_struct (t);
  t->laying_out = true;
  gcc_type_depth++;
  bool is_union = t->st && t->st->is_union;
  tree rec = t->gtype;
  if (t->shell)
    t->shell = false;
  else
    {
      rec = make_node (is_union ? UNION_TYPE : RECORD_TYPE);
      t->gtype = rec;
      name_struct_record (rec, t);
    }
  std::vector<tree> fields;
  /* Explicit layouts: @[offset: N] on fields and @[size: N] on the
     struct, realized with padding fields; @[aligned] / @[aligned: N].  */
  const Attrs *sattrs = t->decl ? &t->decl->attrs : nullptr;
  bool packed = t->st && t->st->is_packed;
  unsigned HOST_WIDE_INT cur = 0, max_align = 1;
  int npad = 0;
  auto add_padding = [&] (unsigned HOST_WIDE_INT n) {
    char nm[32];
    snprintf (nm, sizeof nm, "__pad%d", npad++);
    tree pt = build_array_type_nelts (unsigned_char_type_node, n);
    tree pf = make_field (nm, pt, rec);
    DECL_ARTIFICIAL (pf) = 1;
    fields.push_back (pf);
    cur += n;
  };
  if (t->st)
    for (auto &fi : t->st->fields)
      {
	tree ft = gcc_type (fi.type);
	if (ft == error_mark_node)
	  ft = integer_type_node;
	if (!is_union && COMPLETE_TYPE_P (ft)
	    && tree_fits_uhwi_p (TYPE_SIZE_UNIT (ft)))
	  {
	    unsigned HOST_WIDE_INT al = packed ? 1 : wanted_align (ft);
	    if (al > max_align)
	      max_align = al;
	    unsigned HOST_WIDE_INT at = (cur + al - 1) / al * al;
	    const Attr *oa = fi.attrs ? find_attr (*fi.attrs, "offset")
				      : nullptr;
	    if (oa && oa->has_arg)
	      {
		unsigned HOST_WIDE_INT want = strtoull (oa->arg.c_str (),
							 nullptr, 10);
		if (want < at || want % al != 0)
		  error_at (fi.loc, "field %qs cannot be at offset %wu",
			    fi.name.c_str (), want);
		else if (want > cur)
		  add_padding (want - cur);
		at = want;
	      }
	    cur = at + tree_to_uhwi (TYPE_SIZE_UNIT (ft));
	  }
	tree f = make_field (fi.name.c_str (), ft, rec);
	/* As the C front end does: the layout of a packed struct goes by
	   its fields.  */
	if (packed && TYPE_ALIGN (ft) > BITS_PER_UNIT)
	  DECL_PACKED (f) = 1;
	if (fi.is_volatile)
	  mark_volatile_decl (f, fi.type);
	if (fi.is_atomic)
	  mark_atomic_decl (f, false);
	fi.field = f;
	fields.push_back (f);
      }
  if (sattrs && !is_union)
    if (const Attr *sa = find_attr (*sattrs, "size"))
      if (sa->has_arg)
	{
	  unsigned HOST_WIDE_INT want = strtoull (sa->arg.c_str (), nullptr,
						  10);
	  if (want < cur)
	    error_at (sa->loc, "struct %qs needs %wu bytes, more than its "
		      "@[size: %wu]", t->name.c_str (), cur, want);
	  else if (want > cur)
	    add_padding (want - cur);
	}
  if (packed)
    TYPE_PACKED (rec) = 1;
  if (sattrs)
    if (const Attr *aa = find_attr (*sattrs, "aligned"))
      {
	unsigned HOST_WIDE_INT al = aa->has_arg
	  ? strtoull (aa->arg.c_str (), nullptr, 10)
	  : BIGGEST_ALIGNMENT / BITS_PER_UNIT;
	if (al == 0 || (al & (al - 1)) != 0)
	  error_at (aa->loc, "alignment must be a power of 2");
	else
	  {
	    SET_TYPE_ALIGN (rec, al * BITS_PER_UNIT);
	    TYPE_USER_ALIGN (rec) = 1;
	  }
      }
  (void) max_align;
  finish_record (rec, fields, t->cname, t->is_c, t);
  if (packed && !is_union && !t->is_c)
    check_packed_refs (t, rec);
  t->laying_out = false;
  rest_of_type_compilation (rec, 1);
  if (!incomplete_arrays.empty ())
    lay_out_incomplete_arrays ();
  if (--gcc_type_depth == 0)
    lay_out_pending_types ();
}

/* Whether a value of type T holds references to what the collector manages;
   a voidptr and a reference to a C type are the programmer's to keep.  */

static bool
holds_managed_refs (VType *t, int depth = 0)
{
  VType *u = t ? unalias (t) : nullptr;
  if (!u || is_error (u) || depth > 16)
    return false;
  switch (u->kind)
    {
    case TK_STRING: case TK_ARRAY: case TK_MAP: case TK_CHAN: case TK_FN:
    case TK_IFACE: case TK_SHARED: case TK_THREAD:
      return true;
    case TK_PTR:
      return u->elem && !unalias (u->elem)->is_c;
    case TK_FIXED: case TK_OPTION: case TK_RESULT:
      return u->kind == TK_RESULT || holds_managed_refs (u->elem, depth + 1);
    case TK_SUM:
      for (VType *v : sum_variants (u))
	if (holds_managed_refs (v, depth + 1))
	  return true;
      return false;
    case TK_STRUCT:
      if (u->is_c || !u->st)
	return false;
      for (auto &f : u->st->fields)
	if (holds_managed_refs (f.type, depth + 1))
	  return true;
      return false;
    default:
      return false;
    }
}

/* Refuse the packed struct T, of the layout REC, where the collector does not
   see a reference in it: it looks for them where they are aligned, and would
   free what is still in use.  Align a struct with references, of which the
   packed layout aligns none, as they are, wherever it is: a module does not
   know whether the program has a collector.  */

static void
check_packed_refs (VType *t, tree rec)
{
  bool any = false, aligned = true;
  for (auto &f : t->st->fields)
    if (f.field && holds_managed_refs (f.type))
      {
	any = true;
	aligned &= int_byte_position (f.field) % POINTER_SIZE_UNITS == 0;
      }
  if (!any)
    return;
  if (aligned && int_size_in_bytes (rec) % POINTER_SIZE_UNITS == 0)
    {
      if (TYPE_ALIGN (rec) < POINTER_SIZE)
	{
	  SET_TYPE_ALIGN (rec, POINTER_SIZE);
	  TYPE_USER_ALIGN (rec) = 1;
	}
      return;
    }
  if (flag_v_gc_mode != 0)
    return;
  for (auto &f : t->st->fields)
    if (f.field && holds_managed_refs (f.type))
      {
	if (int_byte_position (f.field) % POINTER_SIZE_UNITS != 0)
	  {
	    stricter_rule (f.loc, Upstream::none, "field %qs of the "
			   "%<@[packed]%> struct %qs holds references where "
			   "they are not aligned, which the garbage collector "
			   "does not see; put it first, or use "
			   "%<-fv-gc=none%>", f.name.c_str (),
			   t->name.c_str ());
	    return;
	  }
      }
  stricter_rule (t->decl ? t->decl->loc : UNKNOWN_LOCATION, Upstream::none,
		 "the %<@[packed]%> struct %qs holds references, which are "
		 "not aligned in an array of it, as its size is no multiple "
		 "of %d, and which the garbage collector does not see then",
		 t->name.c_str (), (int) POINTER_SIZE_UNITS);
}

tree
field_decl (VType *t, const std::string &name)
{
  t = unalias (t);
  if (t->kind != TK_STRUCT)
    return NULL_TREE;
  complete_struct (t);
  for (auto &fi : t->st->fields)
    if (fi.name == name)
      return fi.field;
  return NULL_TREE;
}

std::string
mangle_type (VType *t)
{
  return t ? t->cname : std::string ("void");
}

} // namespace vfe
