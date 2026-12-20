/* v-module.cc -- V modules, declarations and type resolution.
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
#include "cppdefault.h"
#include "v-frontend.h"
#include "v-lower.h"
#include <dirent.h>
#include <sys/stat.h>
#include "diagnostics/buffering.h"

#ifndef V_DEFAULT_VLIB_DIR
#define V_DEFAULT_VLIB_DIR "/usr/lib/gcc/vlib"
#endif
#ifndef V_TARGET_MACHINE
#define V_TARGET_MACHINE "unknown-unknown-linux-gnu"
#endif

namespace vfe {

Compiler comp;

/* ---------------------------------------------------------------------
   Target description for $if.  */

static std::string target_triple = V_TARGET_MACHINE;

static bool
triple_has (const char *s)
{
  return target_triple.find (s) != std::string::npos;
}

std::string
target_os_name ()
{
  if (triple_has ("android"))
    return "android";
  if (triple_has ("linux"))
    return "linux";
  if (triple_has ("darwin") || triple_has ("macos"))
    return "macos";
  if (triple_has ("mingw") || triple_has ("cygwin") || triple_has ("windows"))
    return "windows";
  if (triple_has ("freebsd"))
    return "freebsd";
  if (triple_has ("openbsd"))
    return "openbsd";
  if (triple_has ("netbsd"))
    return "netbsd";
  if (triple_has ("dragonfly"))
    return "dragonfly";
  if (triple_has ("solaris"))
    return "solaris";
  if (triple_has ("haiku"))
    return "haiku";
  if (triple_has ("qnx"))
    return "qnx";
  if (triple_has ("gnu"))
    return "gnu";
  return "none";
}

static std::string
target_arch_name ()
{
  if (triple_has ("x86_64") || triple_has ("amd64"))
    return "amd64";
  if (triple_has ("aarch64") || triple_has ("arm64"))
    return "arm64";
  if (target_triple.compare (0, 1, "i") == 0 && triple_has ("86"))
    return "i386";
  if (triple_has ("riscv64"))
    return "rv64";
  if (triple_has ("riscv32"))
    return "rv32";
  if (triple_has ("s390x"))
    return "s390x";
  if (triple_has ("powerpc64le") || triple_has ("ppc64le"))
    return "ppc64le";
  if (triple_has ("loongarch64"))
    return "loongarch64";
  if (target_triple.compare (0, 3, "arm") == 0)
    return "arm32";
  return "unknown";
}

/* Whether the program spawns threads, as the official compiler takes it
   for `$if threads`: whether its functions have `spawn` or `go`.  */

static bool expr_spawns (Expr *e);

static bool
block_spawns (Block *b)
{
  if (!b)
    return false;
  for (Stmt *s : b->stmts)
    {
      if (!s)
	continue;
      for (Expr *x : s->lhs)
	if (expr_spawns (x))
	  return true;
      for (Expr *x : s->rhs)
	if (expr_spawns (x))
	  return true;
      if (expr_spawns (s->expr) || expr_spawns (s->msg))
	return true;
      Block tmp;
      for (Stmt *x : { s->init, s->post, s->else_stmt })
	if (x)
	  tmp.stmts.push_back (x);
      if (block_spawns (&tmp) || block_spawns (s->body))
	return true;
    }
  return false;
}

static bool
expr_spawns (Expr *e)
{
  if (!e)
    return false;
  if (e->kind == E_SPAWN)
    return true;
  if (e->kind == E_FN_LIT && e->fn && block_spawns (e->fn->body))
    return true;
  if (expr_spawns (e->a) || expr_spawns (e->b) || expr_spawns (e->c))
    return true;
  for (Expr *x : e->args)
    if (expr_spawns (x))
      return true;
  if (block_spawns (e->block))
    return true;
  for (auto &br : e->ifs)
    if (expr_spawns (br.cond) || block_spawns (br.body))
      return true;
  for (auto &br : e->matches)
    if (block_spawns (br.body))
      return true;
  for (auto &br : e->selects)
    {
      Block tmp;
      if (br.stmt)
	tmp.stmts.push_back (br.stmt);
      if (block_spawns (&tmp) || block_spawns (br.body))
	return true;
    }
  return false;
}

static bool
program_spawns ()
{
  for (Module *m : comp.module_order)
    for (FnInfo *f : m->all_fns)
      if (f->decl && !f->generic_of && block_spawns (f->decl->body))
	return true;
  return false;
}

/* Whether libv makes the thunks of closures for the target (see
   V_CLOSURE_THUNKS in libv/runtime/v.h), which then need no memory that
   is writable and executable.  */

bool
closure_thunks_p ()
{
  if (POINTER_SIZE != 64)
    return false;
  std::string arch = target_arch_name ();
  std::string os = target_os_name ();
  if (arch == "amd64")
    return true;
  return arch == "arm64" && os != "macos" && os != "windows"
	 && !BYTES_BIG_ENDIAN;
}

bool
comptime_ident_true (const std::string &n, bool is_custom, bool *known)
{
  if (known)
    *known = true;
  if (is_custom)
    {
      /* As with the official compiler, `new_int ?` holds where int is as
	 wide as a pointer, 64 bits.  */
      if (n == "new_int" && POINTER_SIZE == 64)
	return true;
      auto it = opts.defines.find (n);
      /* libv's builtin has no arenas, which the official one lacks with
	 this option.  */
      if (n == "no_builtin_arena" && it == opts.defines.end ())
	return true;
      return it != opts.defines.end () && it->second != "false"
	     && it->second != "0";
    }
  std::string os = target_os_name ();
  std::string arch = target_arch_name ();
  bool is_bsd = os == "freebsd" || os == "openbsd" || os == "netbsd"
		|| os == "dragonfly" || os == "macos";
  if (n == "linux")
    return os == "linux" || os == "android";
  if (n == "windows")
    return os == "windows";
  if (n == "macos" || n == "darwin" || n == "mac")
    return os == "macos";
  if (n == "ios")
    return false;
  if (n == "android")
    return os == "android";
  if (n == "termux")
    return false;
  if (n == "freebsd" || n == "openbsd" || n == "netbsd" || n == "dragonfly"
      || n == "solaris" || n == "haiku" || n == "qnx" || n == "gnu")
    return os == n;
  if (n == "bsd")
    return is_bsd && os != "macos";
  if (n == "serenity" || n == "vinix" || n == "plan9" || n == "hpux"
      || n == "mach" || n == "emscripten" || n == "wasm32_emscripten"
      || n == "wasm32_wasi" || n == "wasi")
    return false;
  if (n == "unix" || n == "nix")
    return os != "windows" && os != "none";
  if (n == "gcc")
    return true;
  if (n == "tinyc" || n == "clang" || n == "msvc" || n == "mingw"
      || n == "cplusplus" || n == "cpp")
    return false;
  if (n == "amd64" || n == "x86_64")
    return arch == "amd64";
  if (n == "arm64" || n == "aarch64")
    return arch == "arm64";
  if (n == "i386" || n == "x86")
    return arch == "i386";
  if (n == "arm32")
    return arch == "arm32";
  if (n == "rv64" || n == "riscv64")
    return arch == "rv64";
  if (n == "rv32" || n == "riscv32")
    return arch == "rv32";
  if (n == "s390x" || n == "ppc64le" || n == "loongarch64")
    return arch == n;
  if (n == "x64")
    return POINTER_SIZE == 64;
  if (n == "x32")
    return POINTER_SIZE == 32;
  if (n == "little_endian")
    return !BYTES_BIG_ENDIAN;
  if (n == "big_endian")
    return BYTES_BIG_ENDIAN;
  if (n == "debug")
    return debug_info_level != DINFO_LEVEL_NONE;
  if (n == "test")
    return flag_v_test;
  if (n == "freestanding" || n == "bare")
    return opts.freestanding;
  if (n == "glibc")
    return !opts.freestanding && os == "linux" && !triple_has ("musl")
	   && !triple_has ("android");
  if (n == "musl")
    return triple_has ("musl");
  if (n == "no_bounds_checking")
    return !flag_bounds_check;
  if (n == "threads")
    return program_spawns ();
  if (n == "gcboehm" || n == "gcboehm_full")
    return !opts.freestanding && flag_v_gc_mode == 0;
  if (n == "no_main")
    return !flag_v_main;
  if (n == "fast_math")
    return flag_unsafe_math_optimizations;
  if (n == "no_segfault_handler" || n == "no_backtrace")
    return true;
  if (n == "native" || n == "js" || n == "js_node" || n == "js_browser"
      || n == "js_freestanding" || n == "interpreter" || n == "es5"
      || n == "profile" || n == "wasm32" || n == "autofree"
      || n == "prealloc" || n == "apk" || n == "manualfree"
      || n == "new_int" || n == "vgc" || n == "race")
    return n == "new_int";
  /* Unknown identifiers are custom flags without `?'.  */
  if (known)
    *known = false;
  return comptime_ident_true (n, true);
}

/* The literal E as text that tells its kind and value apart, for the
   comparisons of compile-time conditions outside functions.  */

static bool
static_literal (Expr *e, std::string &out)
{
  if (!e)
    return false;
  switch (e->kind)
    {
    case E_PAREN:
      return static_literal (e->a, out);
    case E_STRING:
      out = "s" + e->name;
      return true;
    case E_BOOL:
      out = e->flag ? "btrue" : "bfalse";
      return true;
    case E_INT:
      {
	bool ok = false;
	long long v = parse_int_text (e->name, &ok);
	if (!ok)
	  return false;
	out = "i" + std::to_string (v);
	return true;
      }
    default:
      return false;
    }
}

bool
eval_static_condition (Expr *e)
{
  if (!e)
    return false;
  switch (e->kind)
    {
    case E_IDENT:
      return comptime_ident_true (e->name, false);
    case E_BOOL:
      return e->flag;
    case E_PAREN:
      return eval_static_condition (e->a);
    case E_PREFIX:
      if (e->op == T_NOT)
	return !eval_static_condition (e->a);
      break;
    case E_INFIX:
      if (e->op == T_AND)
	return eval_static_condition (e->a) && eval_static_condition (e->b);
      if (e->op == T_OR)
	return eval_static_condition (e->a) || eval_static_condition (e->b);
      if (e->op == T_EQ || e->op == T_NE)
	{
	  std::string a, b;
	  if (static_literal (e->a, a) && static_literal (e->b, b))
	    return (a == b) == (e->op == T_EQ);
	}
      if ((e->op == K_IN || e->op == T_NOT_IN) && e->b
	  && e->b->kind == E_ARRAY_LIT)
	{
	  std::string a, b;
	  bool found = false, ok = static_literal (e->a, a);
	  for (Expr *x : e->b->args)
	    {
	      ok = ok && static_literal (x, b);
	      found |= ok && a == b;
	    }
	  if (ok)
	    return found == (e->op == K_IN);
	}
      break;
    case E_OR:
      /* `name ?` - a custom define.  */
      if (e->a && e->a->kind == E_IDENT)
	return comptime_ident_true (e->a->name, true);
      return eval_static_condition (e->a);
    case E_COMPTIME_CALL:
      if (e->name == "pkgconfig")
	return false;
      if (e->name == "d" && e->args.size () == 2
	  && e->args[0]->kind == E_STRING)
	{
	  auto it = opts.defines.find (e->args[0]->name);
	  if (it != opts.defines.end ())
	    return it->second != "false" && it->second != "0";
	  return e->args[1]->kind == E_BOOL && e->args[1]->flag;
	}
      break;
    default:
      break;
    }
  error_at (e->loc, "unsupported compile-time condition");
  return false;
}

/* ---------------------------------------------------------------------
   Module loading.  */

static bool
is_dir (const std::string &p)
{
  struct stat st;
  return stat (p.c_str (), &st) == 0 && S_ISDIR (st.st_mode);
}

static std::string
dir_of (const std::string &p)
{
  size_t s = p.rfind ('/');
  if (s == std::string::npos)
    return ".";
  if (s == 0)
    return "/";
  return p.substr (0, s);
}

static bool
read_file (const std::string &path, std::string &out)
{
  FILE *f = fopen (path.c_str (), "rb");
  if (!f)
    return false;
  char buf[65536];
  size_t n;
  while ((n = fread (buf, 1, sizeof buf, f)) > 0)
    out.append (buf, n);
  fclose (f);
  return true;
}

static bool
ends_with (const std::string &s, const std::string &suffix)
{
  return s.size () >= suffix.size ()
	 && s.compare (s.size () - suffix.size (), suffix.size (), suffix) == 0;
}

/* The architecture that an architecture name of a file name means, as
   the official compiler reads them.  */

static std::string
normalized_arch (const std::string &a)
{
  if (a == "amd64" || a == "x64" || a == "x86_64")
    return "amd64";
  if (a == "arm64" || a == "aarch64")
    return "arm64";
  if (a == "x86" || a == "i386" || a == "i486" || a == "i586" || a == "i686"
      || a == "x32" || a == "x86_32" || a == "ia-32" || a == "ia32")
    return "i386";
  if (a == "rv32" || a == "riscv32")
    return "rv32";
  if (a == "rv64" || a == "riscv64")
    return "rv64";
  return a;
}

static const char *const file_archs[] = {
  "amd64", "x64", "x86_64", "arm64", "aarch64", "x86", "i386", "i486",
  "i586", "i686", "x32", "x86_32", "ia-32", "ia32", "arm32", "rv32",
  "riscv32", "rv64", "riscv64", "ppc", "ppc64", "ppc64le", "s390x",
  "loongarch64", "sparc64", "wasm32", NULL
};

/* Whether file NAME names another architecture than the target's, with
   `.ARCH.` or `_ARCH.`, as `bits.arm64.v`.  */

static bool
other_arch_file (const std::string &name)
{
  std::string target = target_arch_name ();
  for (int i = 0; file_archs[i]; i++)
    {
      std::string a = file_archs[i];
      if (normalized_arch (a) == target)
	continue;
      if (name.find ("." + a + ".") != std::string::npos
	  || name.find ("_" + a + ".") != std::string::npos)
	return true;
    }
  return false;
}

/* The stem of the file at PATH that the files which may define the same
   functions share, as `bits' for bits.v and bits.amd64.v; sets
   *SPECIALIZED when the file is one of a backend or an architecture.  */

static std::string
override_stem (const std::string &path, bool *specialized)
{
  *specialized = false;
  std::string f = path.substr (path.rfind ('/') + 1);
  if (!ends_with (f, ".v"))
    return f;
  std::string stem = f.substr (0, f.size () - 2);
  size_t dot = stem.rfind ('.');
  if (dot == std::string::npos)
    return stem;
  std::string suf = stem.substr (dot + 1);
  bool known = suf == "c" || suf == "js" || suf == "native" || suf == "wasm"
	       || suf == "aarch32" || suf == "arm" || suf == "armv7"
	       || suf == "armv7l" || suf == "risc-v32" || suf == "risc-v64"
	       || suf == "risc-v" || suf == "riscv" || suf == "ppc32"
	       || suf == "powerpc";
  for (int i = 0; file_archs[i]; i++)
    if (suf == file_archs[i])
      known = true;
  if (!known)
    return stem;
  *specialized = true;
  return stem.substr (0, dot);
}

/* As with the official compiler, a function defined in a file of a
   backend or an architecture, as bits.amd64.v, overrides one of the
   same name in a file of the same stem, as bits.v.  Gives 1 when the
   definition in file B overrides the one in file A, -1 when that in A
   stays, and 0 when they are not of such files.  */

static int
source_override (FileUnit *a, FileUnit *b)
{
  if (!a || !b || a == b)
    return 0;
  bool sa, sb;
  std::string ta = override_stem (a->path, &sa);
  std::string tb = override_stem (b->path, &sb);
  if (ta != tb || (!sa && !sb)
      || a->path.substr (0, a->path.rfind ('/'))
	 != b->path.substr (0, b->path.rfind ('/')))
    return 0;
  return sb ? 1 : -1;
}

/* Decide whether a file of a module directory is compiled for this
   target, following the V file name conventions.  */

static bool
file_selected (const std::string &name,
	       const std::vector<std::string> &all_names)
{
  if (!ends_with (name, ".v"))
    return false;
  if (ends_with (name, "_test.v") || ends_with (name, "_test.c.v"))
    return false;
  if (ends_with (name, ".js.v") || ends_with (name, ".native.v")
      || ends_with (name, ".wasm.v") || ends_with (name, ".go.v"))
    return false;
  std::string base = name.substr (0, name.size () - 2);
  if (ends_with (base, ".c"))
    base = base.substr (0, base.size () - 2);
  /* _d_flag / _notd_flag.  */
  size_t d = base.rfind ("_notd_");
  if (d != std::string::npos)
    return !comptime_ident_true (base.substr (d + 6), true);
  d = base.rfind ("_d_");
  if (d != std::string::npos)
    return comptime_ident_true (base.substr (d + 3), true);
  if (other_arch_file (name))
    return false;
  std::string os = target_os_name ();
  static const char *const oses[] = {
    "linux", "windows", "macos", "darwin", "freebsd", "openbsd", "netbsd",
    "dragonfly", "android", "solaris", "haiku", "qnx", "ios", "termux",
    "serenity", "vinix", "plan9", "wasm32", "emscripten", "js", "bsd", "nix",
    "default", "gnu", "freestanding", "bare", NULL
  };
  size_t us = base.rfind ('_');
  if (us == std::string::npos)
    return true;
  std::string suf = base.substr (us + 1);
  bool known = false;
  for (int i = 0; oses[i]; i++)
    if (suf == oses[i])
      known = true;
  if (!known)
    return true;
  bool is_bsd = os == "freebsd" || os == "openbsd" || os == "netbsd"
		|| os == "dragonfly" || os == "macos";
  if (suf == "freestanding" || suf == "bare")
    return opts.freestanding;
  if (suf == "nix")
    return os != "windows" && os != "none" && !opts.freestanding;
  if (suf == "bsd")
    return is_bsd;
  if (suf == "darwin" || suf == "macos")
    return os == "macos";
  if (suf == "default")
    {
      /* Only if there is no more specific file for this target.  */
      std::string stem = base.substr (0, us);
      for (auto &other : all_names)
	{
	  if (other == name)
	    continue;
	  if (other.compare (0, stem.size () + 1, stem + "_") != 0)
	    continue;
	  std::string ob = other.substr (stem.size () + 1);
	  size_t dot = ob.find ('.');
	  if (dot != std::string::npos)
	    ob = ob.substr (0, dot);
	  if (ob == os || (ob == "nix" && os != "windows")
	      || (ob == "bsd" && is_bsd)
	      || ((ob == "darwin" || ob == "macos") && os == "macos"))
	    return false;
	}
      return true;
    }
  if (opts.freestanding)
    return false;
  if (suf == "linux")
    return os == "linux" || os == "android";
  return suf == os;
}

static void
add_unique (std::vector<std::string> &v, const std::string &s)
{
  for (auto &x : v)
    if (x == s)
      return;
  v.push_back (s);
}

static void
init_search_dirs (const std::string &root_dir)
{
  if (!comp.search_dirs.empty ())
    return;
  add_unique (comp.search_dirs, root_dir);
  for (auto &d : opts.import_paths)
    add_unique (comp.search_dirs, d);
  size_t n_user = comp.n_user_dirs = comp.search_dirs.size ();
  if (!opts.nostdinc)
    {
      if (opts.iprefix)
	{
	  std::string p = opts.iprefix;
	  if (!p.empty () && p.back () != '/')
	    p += '/';
	  add_unique (comp.search_dirs, p + "vlib");
	}
      add_unique (comp.search_dirs, V_DEFAULT_VLIB_DIR);
    }
  for (size_t i = 0; i < comp.search_dirs.size (); i++)
    comp.lib_dirs.push_back (i >= n_user
			     || is_dir (comp.search_dirs[i] + "/builtin"));
}

/* Whether M is a module that programs get by linking with libv, rather than
   one of another library with V's builtin modules, as those of a checkout
   of V are.  */

bool
module_in_libv (Module *m)
{
  if (!m->is_vlib || opts.nostdinc)
    return m->is_vlib;
  std::string rel;
  for (char c : m->path)
    rel += c == '.' ? '/' : c;
  for (size_t i = comp.n_user_dirs; i < comp.search_dirs.size (); i++)
    if (is_dir (comp.search_dirs[i] + "/" + rel))
      return true;
  return false;
}

static std::string find_module_dir (const std::string &path,
				    const std::string &rel,
				    const std::string &importer,
				    bool *from_vlib, std::string *canonical);
static std::string real_dir (const std::string &dir);
static bool in_library (const std::string &dir);
static std::string quick_module_name (const std::string &path);

/* The names of the types that the @[generated] files of the module NAME in
   the directory DIR declare without a capital letter first, or those of
   all modules there if NAME is empty.  */

static std::set<std::string>
generated_type_names (const std::string &dir, const std::string &name)
{
  static std::map<std::string, std::set<std::string> > known;
  auto k = known.insert (std::make_pair (dir + ":" + name,
					 std::set<std::string> ()));
  std::set<std::string> &out = k.first->second;
  DIR *d = k.second ? opendir (dir.c_str ()) : nullptr;
  if (!d)
    return out;
  std::vector<std::string> names;
  while (struct dirent *de = readdir (d))
    if (ends_with (de->d_name, ".v"))
      names.push_back (de->d_name);
  closedir (d);
  for (auto &n : names)
    {
      std::string buf;
      if (!file_selected (n, names) || !read_file (dir + "/" + n, buf)
	  || buf.find ("@[generated]") == std::string::npos
	  || (!name.empty () && quick_module_name (dir + "/" + n) != name))
	continue;
      for (size_t i = 0; i < buf.size (); i = buf.find ('\n', i) + 1)
	{
	  size_t p = i;
	  if (buf.compare (p, 4, "pub ") == 0)
	    p += 4;
	  for (const char *kw : { "struct ", "union ", "enum ", "interface ",
				  "type " })
	    if (buf.compare (p, strlen (kw), kw) == 0)
	      {
		size_t s = p + strlen (kw), e = s;
		while (e < buf.size () && (ISALNUM (buf[e]) || buf[e] == '_'))
		  e++;
		if (e > s && !ISUPPER (buf[s]) && !ISDIGIT (buf[s]))
		  out.insert (buf.substr (s, e - s));
	      }
	  if (buf.find ('\n', i) == std::string::npos)
	    break;
	}
    }
  return out;
}

static FileUnit *
parse_one_file (const std::string &path)
{
  std::string buf;
  if (!read_file (path, buf))
    {
      error ("cannot read %qs: %m", path.c_str ());
      return nullptr;
    }
  std::vector<Token> toks;
  const char *fname = ggc_strdup (path.c_str ());
  lex_file (fname, buf.data (), buf.size (), toks);
  /* The types of @[generated] files, whose names do not tell them.  */
  std::string dir = dir_of (path);
  std::set<std::string> imported;
  for (size_t i = 0; i + 1 < toks.size (); i++)
    if (toks[i].kind == K_IMPORT && toks[i + 1].kind == T_NAME)
      {
	std::string mod = toks[++i].val, rel, canonical;
	while (i + 2 < toks.size () && toks[i + 1].kind == T_DOT
	       && toks[i + 2].kind == T_NAME)
	  mod += "." + toks[i += 2].val;
	for (char c : mod)
	  rel += c == '.' ? '/' : c;
	bool from_vlib = false;
	std::string md = find_module_dir (mod, rel, dir, &from_vlib,
					  &canonical);
	if (!md.empty () && !from_vlib)
	  for (auto &n : generated_type_names (md, ""))
	    imported.insert (n);
      }
  FileUnit *fu = parse_file (fname, toks,
			     generated_type_names (dir,
						   quick_module_name (path)),
			     imported, eval_static_condition);
  /* A .vsh script imports os, and uses its public functions and
     constants without the module's name, as V's documentation has it.  */
  if (fu && ends_with (path, ".vsh"))
    {
      bool have = false;
      for (auto &imp : fu->imports)
	if (imp.path == "os")
	  {
	    imp.all_symbols = true;
	    have = true;
	  }
      if (!have)
	{
	  ImportDecl imp;
	  imp.path = "os";
	  imp.alias = "os";
	  imp.all_symbols = true;
	  fu->imports.push_back (imp);
	}
    }
  if (flag_v_dump_ast && fu)
    dump_file_unit (fu, stderr);
  return fu;
}

static std::string
module_cprefix (const std::string &path)
{
  std::string s;
  for (char c : path)
    {
      if (c == '.')
	s += "__";
      else
	s += c;
    }
  return s;
}

static Module *
new_module (const std::string &path)
{
  Module *m = new Module ();
  m->path = path;
  size_t dot = path.rfind ('.');
  m->name = dot == std::string::npos ? path : path.substr (dot + 1);
  m->cprefix = module_cprefix (path);
  comp.modules[path] = m;
  return m;
}

static void collect_pass1 (Module *m);
static void collect_pass2 (Module *m);

static void
load_imports (Module *m)
{
  for (auto *fu : m->files)
    for (auto &imp : fu->imports)
      {
	Module *dep = load_module (imp.path, imp.loc, dir_of (fu->path));
	/* A module that the import is an alias of.  */
	if (dep)
	  imp.path = dep->path;
	if (!dep)
	  continue;
	bool have = false;
	for (auto *d : m->deps)
	  if (d == dep)
	    have = true;
	if (!have)
	  m->deps.push_back (dep);
      }
}

static void
build_file_scope (FileUnit *fu)
{
  FileScope &fs = comp.scopes[fu];
  for (auto &imp : fu->imports)
    {
      auto it = comp.modules.find (imp.path);
      if (it == comp.modules.end ())
	continue;
      fs.aliases[imp.alias] = it->second;
      for (auto &sym : imp.symbols)
	fs.symbols[sym] = std::make_pair (it->second, sym);
      if (imp.all_symbols)
	fs.all_of.push_back (it->second);
    }
  /* As with the official compiler, what a module other than main declares
     may be named with the module's name in the module itself, as V's
     documentation has it for constants, but where a global or a constant of
     the module, whose fields it then reads, has that name.  */
  if (!fu->mod || fu->mod->name == "main" || fs.aliases.count (fu->mod->name))
    return;
  for (auto *f : fu->mod->files)
    for (auto *d : f->decls)
      if ((d->kind == D_GLOBAL || d->kind == D_CONST)
	  && d->name == fu->mod->name)
	return;
  fs.aliases[fu->mod->name] = fu->mod;
}

void
import_symbol (FileScope &fs, const std::string &name)
{
  if (fs.all_of.empty () || fs.symbols.count (name))
    return;
  for (Module *m : fs.all_of)
    {
      auto f = m->fns.find (name);
      auto c = m->consts.find (name);
      if ((f != m->fns.end () && f->second->decl && f->second->decl->is_pub)
	  || (c != m->consts.end () && c->second->decl
	      && c->second->decl->is_pub))
	{
	  fs.symbols[name] = std::make_pair (m, name);
	  return;
	}
    }
}

FileScope &
file_scope (FileUnit *fu)
{
  return comp.scopes[fu];
}

/* The module that the V file PATH declares, read quickly from its first
   lines: "main" without a module clause.  */

static std::string
quick_module_name (const std::string &path)
{
  FILE *f = fopen (path.c_str (), "r");
  if (!f)
    return "";
  char buf[4096];
  bool in_comment = false;
  std::string res = "main";
  while (fgets (buf, sizeof buf, f))
    {
      std::string l = buf;
      size_t b = l.find_first_not_of (" \t\r\n");
      if (b == std::string::npos)
	continue;
      l = l.substr (b);
      if (in_comment)
	{
	  if (l.find ("*/") != std::string::npos)
	    in_comment = false;
	  continue;
	}
      if (l.compare (0, 2, "//") == 0 || l.compare (0, 2, "@[") == 0
	  || l.compare (0, 2, "#!") == 0)
	continue;
      if (l.compare (0, 2, "/*") == 0)
	{
	  in_comment = l.find ("*/", 2) == std::string::npos;
	  continue;
	}
      if (l.compare (0, 7, "module ") == 0)
	{
	  size_t s = l.find_first_not_of (" \t", 7);
	  size_t e = s == std::string::npos ? s
		     : l.find_first_of (" \t\r\n/", s);
	  if (s != std::string::npos)
	    res = l.substr (s, e == std::string::npos ? e : e - s);
	}
      break;
    }
  fclose (f);
  return res;
}

/* Whether a V file of the directory DIR declares the module NAME.  */

static bool
dir_declares_module (const std::string &dir, const std::string &name)
{
  if (dir.empty () || name == "main")
    return false;
  DIR *d = opendir (dir.c_str ());
  if (!d)
    return false;
  bool found = false;
  while (struct dirent *de = readdir (d))
    {
      std::string n = de->d_name;
      if (ends_with (n, ".v") && !ends_with (n, "_test.v")
	  && quick_module_name (dir + "/" + n) == name)
	{
	  found = true;
	  break;
	}
    }
  closedir (d);
  return found;
}

/* Load the module that PATH imports at LOC in a file of the directory
   IMPORTER.  A module that another is an alias of has the path that it is
   at, whichever path imports it.  */

Module *
load_module (const std::string &imported, location_t loc,
	     const std::string &importer)
{
  std::string path = imported;
  std::string rel;
  for (char c : path)
    rel += c == '.' ? '/' : c;
  bool from_vlib = false;
  /* The files of the program's own directory may declare modules of
     their own, as V's documentation has it for the top level project
     folder.  */
  bool in_project_folder = path.find ('.') == std::string::npos
			   && !(!importer.empty () && in_library (importer))
			   && dir_declares_module (comp.search_dirs[0], path);
  std::string canonical;
  std::string found = in_project_folder ? comp.search_dirs[0]
		      : find_module_dir (path, rel, importer, &from_vlib,
					 &canonical);
  if (!canonical.empty ())
    path = canonical;
  /* The module of a directory is one, whatever path imports it.  */
  Module *have = nullptr;
  std::string rfound = found.empty () ? found : real_dir (found);
  auto it = comp.modules.find (path);
  if (it != comp.modules.end ())
    {
      have = it->second;
      if (!found.empty () && !in_project_folder && !have->dir.empty ()
	  && real_dir (have->dir) != rfound)
	{
	  error_at (loc, "%qs is the module in %qs here, but the one in %qs "
			 "elsewhere in the program", path.c_str (),
		    rfound.c_str (), real_dir (have->dir).c_str ());
	  return nullptr;
	}
    }
  else if (!found.empty () && !in_project_folder
	   && rfound != real_dir (comp.search_dirs[0]))
    for (auto &kv : comp.modules)
      if (!kv.second->dir.empty () && real_dir (kv.second->dir) == rfound)
	have = kv.second;
  if (have && have->loading)
    {
      if (flag_v_import_cycles)
	{
	  /* The module is still being loaded, further up the chain of
	     imports: what it declares is known once it has been, by the
	     time any code is compiled.  Its names are registered now, for
	     the declarations of the modules loaded until then.  */
	  collect_pass1 (have);
	  return have;
	}
      error_at (loc, "import cycle detected involving module %qs",
		have->path.c_str ());
      inform (loc, "%<-fv-import-cycles%> allows modules to import "
	      "each other in a cycle");
      return nullptr;
    }
  if (have)
    return have;
  if (found.empty ())
    {
      error_at (loc, "cannot find module %qs", path.c_str ());
      inform (loc, "searched beside the importing file, in its project, "
		   "in the %<-I%> directories and the V library "
		   "directories, and above the importing file");
      return nullptr;
    }
  DIR *dir = opendir (found.c_str ());
  if (!dir)
    {
      error_at (loc, "cannot open module directory %qs", found.c_str ());
      return nullptr;
    }
  std::vector<std::string> names;
  while (struct dirent *de = readdir (dir))
    {
      std::string n = de->d_name;
      if (ends_with (n, ".v"))
	names.push_back (n);
    }
  closedir (dir);
  std::sort (names.begin (), names.end ());
  Module *m = new_module (path);
  m->dir = found;
  m->is_vlib = from_vlib;
  m->loading = true;
  for (auto &n : names)
    if (file_selected (n, names)
	&& (!in_project_folder
	    || quick_module_name (found + "/" + n) == path))
      {
	FileUnit *fu = parse_one_file (found + "/" + n);
	if (!fu)
	  continue;
	fu->mod = m;
	if (fu->module_name != m->name)
	  {
	    error_at (fu->module_loc,
		      "module %qs in directory %qs declares module %qs",
		      path.c_str (), found.c_str (), fu->module_name.c_str ());
	  }
	if (find_attr (fu->module_attrs, "strict_map_index"))
	  m->strict_map_index = true;
	m->files.push_back (fu);
      }
  if (m->files.empty ())
    warning_at (loc, 0, "module %qs has no V source files for this target",
		path.c_str ());
  if (path != "builtin" && comp.builtin)
    m->deps.push_back (comp.builtin);
  load_imports (m);
  m->loading = false;
  for (auto *fu : m->files)
    build_file_scope (fu);
  collect_pass1 (m);
  collect_pass2 (m);
  comp.module_order.push_back (m);
  return m;
}

/* The globals that the modules of the program which are not loaded
   declare: global name -> module paths.  A global's name is visible in
   every module of a program, including the modules that do not import
   the module that declares it, as with the official V compiler, which
   compiles the whole program at once.  gvc compiles one module at a
   time, so it looks for such a global, but for the module main, which
   imports all the others, in the directories of the program's modules
   (those of the -I directories, then those under the directory of the
   source files), not in the V library.  */

static std::map<std::string, std::vector<std::string> > *program_globals;

static bool
module_dir_name (const std::string &n)
{
  if (n.empty () || !(ISALPHA (n[0]) || n[0] == '_'))
    return false;
  for (char c : n)
    if (!ISALNUM (c) && c != '_')
      return false;
  return true;
}

static std::string
real_dir (const std::string &dir)
{
  char *rp = realpath (dir.c_str (), nullptr);
  std::string r = rp ? rp : dir;
  free (rp);
  return r;
}

static bool
path_exists (const std::string &p)
{
  struct stat st;
  return stat (p.c_str (), &st) == 0;
}

/* Whether directory DIR holds V files of a module for this build: a
   directory that only holds tests or other modules is none, as with the
   official compiler.  */

static bool
module_has_sources (const std::string &dir)
{
  DIR *d = opendir (dir.c_str ());
  if (!d)
    return false;
  std::vector<std::string> names;
  while (struct dirent *de = readdir (d))
    {
      std::string n = de->d_name;
      if (ends_with (n, ".v"))
	names.push_back (n);
    }
  closedir (d);
  for (auto &n : names)
    if (file_selected (n, names))
      return true;
  return false;
}

/* The project that DIR is part of: the nearest directory at or above it
   with a v.mod, or "".  As with the official compiler, a .v.mod.stop file
   or a .git, .hg or .svn entry ends the search.  */

std::string
project_root_of (const std::string &dir)
{
  std::string cur = real_dir (dir);
  for (;;)
    {
      if (path_exists (cur + "/v.mod"))
	return cur;
      if (path_exists (cur + "/.v.mod.stop") || path_exists (cur + "/.git")
	  || path_exists (cur + "/.hg") || path_exists (cur + "/.svn"))
	return "";
      std::string up = dir_of (cur);
      if (up == cur)
	return "";
      cur = up;
    }
}

/* Whether the module of the program's own file FU is in another module's
   directory in its project, and so has a longer path than its name.  */

bool
nested_module_file_p (FileUnit *fu)
{
  std::string dir = real_dir (dir_of (fu->path));
  std::string root = project_root_of (dir);
  return !root.empty () && dir != root && dir_of (dir) != root;
}

/* The name that the v.mod of directory ROOT gives its package, or "".  */

static std::string
vmod_name (const std::string &root)
{
  std::string buf;
  if (!read_file (root + "/v.mod", buf))
    return "";
  size_t i = buf.find ("name:");
  if (i == std::string::npos)
    return "";
  i = buf.find_first_of ("'\"", i);
  if (i == std::string::npos)
    return "";
  size_t e = buf.find (buf[i], i + 1);
  return e == std::string::npos ? "" : buf.substr (i + 1, e - i - 1);
}

static bool
inside (const std::string &dir, const std::string &root)
{
  return dir == root || dir.compare (0, root.size () + 1, root + "/") == 0;
}

/* Whether the module directory CAND, found above an importer of project
   ROOT, belongs to another project, as a directory that only shares the
   module's name: one outside ROOT whose v.mod does not name MOD.  */

static bool
module_of_other_project (const std::string &cand, const std::string &root,
			 const std::string &mod)
{
  if (root.empty () || inside (real_dir (cand), root))
    return false;
  std::string r = cand;
  while (!path_exists (r + "/v.mod"))
    {
      std::string up = dir_of (r);
      if (up == r)
	return true;
      r = up;
    }
  std::string name = vmod_name (r);
  return name.empty ()
	 || !(name == mod || mod.compare (0, name.size () + 1, name + ".") == 0);
}

/* The directory that the alias.v file of the directory DIR, if it has one,
   gives as the module that DIR is an alias of, `@[alias: 'dir'] module x`,
   as the official compiler reads it: from DIR, and with @VMODROOT for the
   directory of the v.mod that DIR is under; or "".  */

static std::string
alias_target (const std::string &dir)
{
  std::string buf;
  if (!path_exists (dir + "/alias.v") || !read_file (dir + "/alias.v", buf))
    return "";
  auto skip = [&] (size_t i) {
    while (i < buf.size () && ISSPACE (buf[i]))
      i++;
    return i;
  };
  size_t i = buf.find ("@[alias");
  if (i == std::string::npos)
    return "";
  i = skip (i + 7);
  if (i >= buf.size () || buf[i] != ':')
    return "";
  i = skip (i + 1);
  if (i >= buf.size () || (buf[i] != '\'' && buf[i] != '"'))
    return "";
  size_t e = buf.find (buf[i], i + 1);
  if (e == std::string::npos || e == i + 1)
    return "";
  std::string target = buf.substr (i + 1, e - i - 1);
  i = skip (e + 1);
  if (i >= buf.size () || buf[i] != ']'
      || buf.compare (skip (i + 1), 7, "module ") != 0)
    return "";
  size_t at = target.find ("@VMODROOT");
  if (at != std::string::npos)
    {
      std::string root = project_root_of (dir);
      if (root.empty ())
	return "";
      target.replace (at, 9, root);
    }
  return target[0] == '/' ? target : dir + "/" + target;
}

/* The directory of the module that PATH is an alias of under the lookup
   root ROOT: what the alias.v of the directory of PATH, or of a module that
   it is a submodule of, gives; or "".  */

static std::string
aliased_module_dir (const std::string &root, const std::string &path)
{
  for (size_t end = path.size (); end != std::string::npos && end > 0;
       end = path.rfind ('.', end - 1))
    {
      std::string dir = root + "/", rest;
      for (size_t i = 0; i < path.size (); i++)
	(i < end ? dir : rest) += path[i] == '.' ? '/' : path[i];
      std::string target = alias_target (dir);
      if (!target.empty () && module_has_sources (target + rest))
	return real_dir (target + rest);
    }
  return "";
}

/* The path that imports the module in the directory DIR from one of ROOTS:
   the shortest; or "".  */

static std::string
module_path_of (const std::string &dir, const std::vector<std::string> &roots)
{
  for (size_t s = dir.rfind ('/'); s != std::string::npos;
       s = s ? dir.rfind ('/', s - 1) : std::string::npos)
    {
      std::string rel = dir.substr (s + 1);
      for (auto &r : roots)
	if (!r.empty () && path_exists (r + "/" + rel)
	    && real_dir (r + "/" + rel) == dir)
	  {
	    for (char &c : rel)
	      if (c == '/')
		c = '.';
	    return rel;
	  }
    }
  return "";
}

/* Whether DIR is in a directory of a library, which may be one of links to
   the directories of its modules.  */

static bool
in_library (const std::string &dir)
{
  std::string rd = real_dir (dir);
  for (size_t i = 0; i < comp.search_dirs.size (); i++)
    if (comp.lib_dirs[i]
	&& (inside (dir, comp.search_dirs[i])
	    || inside (rd, real_dir (comp.search_dirs[i]))))
      return true;
  return false;
}

/* The directory under which the path of the module in the directory DIR
   starts: `app' for the module x.y in app/x/y; or "" if that is not known,
   as for the module main, whose imports are named as they are written.  */

static std::string
module_base_dir (const std::string &dir)
{
  for (auto &kv : comp.modules)
    {
      Module *m = kv.second;
      if (m->dir.empty () || m->path == "main" || real_dir (m->dir) != dir)
	continue;
      std::string rel = "/" + m->path;
      for (char &c : rel)
	if (c == '.')
	  c = '/';
      if (ends_with (dir, rel.c_str ()))
	return dir.substr (0, dir.size () - rel.size ());
    }
  return "";
}

/* Whether DIR is a directory `modules' that a project used to keep its
   modules in, which V no longer looks modules up in: one of the program's
   project, whose root is ROOT, or of another, but not one that the program
   itself is in.  */

static bool
retired_modules_dir (const std::string &dir, const std::string &root)
{
  size_t s = dir.rfind ('/');
  if (s == std::string::npos || dir.compare (s + 1, dir.size (), "modules")
      || path_exists (dir + "/v.mod") || inside (root, dir))
    return false;
  return inside (root, dir_of (dir)) || path_exists (dir_of (dir) + "/v.mod");
}

/* Whether the V files in DIR are programs, rather than a module.  */

static bool
only_programs_in (const std::string &dir)
{
  DIR *d = opendir (dir.c_str ());
  if (!d)
    return false;
  bool only = true;
  while (struct dirent *de = readdir (d))
    if (ends_with (de->d_name, ".v")
	&& quick_module_name (dir + "/" + de->d_name) != "main")
      only = false;
  closedir (d);
  return only;
}

/* The directory of module PATH, whose directory path under a lookup root
   is REL, for an import in a file of directory IMPORTER (or "" for the
   program's own imports), as the official compiler finds it: in the
   program's project and beside the importing file and its module, but not
   for the library's own imports, in the -I directories and the V library,
   and then in the directories above the importing file, up to one with a
   .v.mod.stop file.  Only a directory with V files for this build is a
   module.  *FROM_VLIB tells whether it is in a library directory, and
   *CANONICAL is the path of the module that PATH is an alias of, if it is
   one.  */

static std::string
find_module_dir (const std::string &path, const std::string &rel,
		 const std::string &importer, bool *from_vlib,
		 std::string *canonical)
{
  /* The module builtin is the library's.  */
  if (path == "builtin")
    {
      for (size_t di = 1; di < comp.search_dirs.size (); di++)
	if (module_has_sources (comp.search_dirs[di] + "/" + rel))
	  {
	    *from_vlib = comp.lib_dirs[di];
	    return comp.search_dirs[di] + "/" + rel;
	  }
      return "";
    }
  std::string from = importer.empty () ? comp.search_dirs[0] : importer;
  static std::string project = project_root_of (comp.search_dirs[0]);
  /* Whether PATH is an alias of another module under ROOT, in CAND.  */
  std::string cand;
  auto aliased = [&] (const std::string &root) {
    cand = aliased_module_dir (root, path);
    if (cand.empty ())
      return false;
    std::vector<std::string> roots = comp.search_dirs;
    roots.insert (roots.begin (), project);
    roots.push_back (root);
    *canonical = module_path_of (cand, roots);
    *from_vlib = in_library (cand);
    return true;
  };
  /* The path of the module in CAND, however the program's module in the
     directory DIR imports it: that from where the path of the importing
     module starts, so that each module that imports it names it alike.  */
  std::string dir = real_dir (from);
  auto name_own = [&] () {
    std::string base = module_base_dir (dir), rd = real_dir (cand);
    if (base.empty () || rd == base || !inside (rd, base))
      return;
    *canonical = rd.substr (base.size () + 1);
    for (char &c : *canonical)
      if (c == '/')
	c = '.';
  };
  if (aliased (from))
    return cand;
  /* Without a v.mod, the project is the program's directory.  */
  std::string root = project.empty () ? real_dir (comp.search_dirs[0])
		     : project;
  bool own = inside (dir, root) && !in_library (from);
  if (own)
    {
      if (aliased (root))
	return cand;
      cand = root + "/" + rel;
      if (module_has_sources (cand))
	{
	  *from_vlib = false;
	  name_own ();
	  return cand;
	}
    }
  cand = from + "/" + rel;
  if (module_has_sources (cand))
    {
      *from_vlib = in_library (cand);
      if (!*from_vlib)
	name_own ();
      return cand;
    }
  /* A module beside the importing one, unless that is in another project,
     or a directory of programs.  */
  std::string up = dir_of (dir);
  if (own && up != dir && !path_exists (dir + "/.v.mod.stop")
      && !retired_modules_dir (up, root)
      && (inside (up, root)
	  || !(path_exists (root + "/v.mod") || path_exists (dir + "/.git")
	       || path_exists (dir + "/.hg") || path_exists (dir + "/.svn"))))
    {
      cand = up + "/" + rel;
      if (real_dir (cand) != dir && module_has_sources (cand)
	  && !only_programs_in (cand))
	{
	  *from_vlib = false;
	  name_own ();
	  return cand;
	}
    }
  for (size_t di = 1; di < comp.search_dirs.size (); di++)
    {
      if (aliased (comp.search_dirs[di]))
	return cand;
      cand = comp.search_dirs[di] + "/" + rel;
      if (module_has_sources (cand))
	{
	  *from_vlib = comp.lib_dirs[di];
	  return cand;
	}
    }
  std::string from_root = project_root_of (from);
  for (std::string cur = dir;;)
    {
      bool retired = retired_modules_dir (cur, root);
      if (!retired && aliased (cur))
	return cand;
      cand = cur + "/" + rel;
      if (!retired && module_has_sources (cand)
	  && !module_of_other_project (cand, from_root, path))
	{
	  *from_vlib = in_library (cand);
	  if (!*from_vlib)
	    name_own ();
	  return cand;
	}
      if (path_exists (cur + "/.v.mod.stop"))
	break;
      std::string above = dir_of (cur);
      if (above == cur)
	break;
      cur = above;
    }
  /* A module of another project may use one that the program supplies.  */
  cand = root + "/" + rel;
  if (!own && !in_library (from) && module_has_sources (cand))
    {
      *from_vlib = false;
      return cand;
    }
  return "";
}

/* The module that the source text BUF declares in its module clause, or
   main without one.  */

static std::string
declared_module (const std::string &buf)
{
  size_t i = 0;
  while (i < buf.size ())
    {
      size_t e = buf.find ('\n', i);
      if (e == std::string::npos)
	e = buf.size ();
      std::string l = buf.substr (i, e - i);
      i = e + 1;
      size_t b = l.find_first_not_of (" \t\r");
      if (b == std::string::npos || l.compare (b, 2, "//") == 0
	  || l.compare (b, 2, "@[") == 0)
	continue;
      if (l.compare (b, 7, "module ") != 0)
	return "main";
      size_t s = l.find_first_not_of (" \t", b + 7);
      size_t t = s == std::string::npos ? s
		 : l.find_first_of (" \t\r/", s);
      return s == std::string::npos ? "" : l.substr (s, t - s);
    }
  return "main";
}

static void
scan_program_globals (const std::string &dir, const std::string &prefix,
		      std::set<std::string> &seen, int depth)
{
  if (depth > 16)
    return;
  DIR *d = opendir (dir.c_str ());
  if (!d)
    return;
  std::vector<std::string> files, subdirs;
  while (struct dirent *de = readdir (d))
    {
      std::string n = de->d_name;
      if (n.empty () || n[0] == '.')
	continue;
      if (ends_with (n, ".v"))
	files.push_back (n);
      else if (module_dir_name (n) && is_dir (dir + "/" + n))
	subdirs.push_back (n);
    }
  closedir (d);
  std::sort (files.begin (), files.end ());
  std::sort (subdirs.begin (), subdirs.end ());
  if (!prefix.empty () && !files.empty () && seen.insert (real_dir (dir)).second)
    for (auto &n : files)
      {
	if (!file_selected (n, files))
	  continue;
	/* Only the files of a module, which declare it, belong to the
	   program, and not its tests.  */
	std::string buf;
	if (n.find ("_test.") != std::string::npos
	    || !read_file (dir + "/" + n, buf)
	    || buf.find ("__global") == std::string::npos
	    || declared_module (buf)
	       != prefix.substr (prefix.rfind ('.') + 1))
	  continue;
	/* The file is only looked at: what is wrong with it is reported
	   if the module is loaded, not now.  */
	diagnostics::buffer quiet (*global_dc);
	diagnostics::buffer *saved = global_dc->get_diagnostic_buffer ();
	global_dc->set_diagnostic_buffer (&quiet);
	FileUnit *fu = parse_one_file (dir + "/" + n);
	global_dc->clear_diagnostic_buffer (quiet);
	global_dc->set_diagnostic_buffer (saved);
	if (!fu)
	  continue;
	for (Decl *dl : fu->decls)
	  if (dl->kind == D_GLOBAL)
	    {
	      auto &paths = (*program_globals)[dl->name];
	      if (std::find (paths.begin (), paths.end (), prefix)
		  == paths.end ())
		paths.push_back (prefix);
	    }
      }
  for (auto &sd : subdirs)
    scan_program_globals (dir + "/" + sd,
			  prefix.empty () ? sd : prefix + "." + sd, seen,
			  depth + 1);
}

/* Whether the module being compiled is the program's own, main or a
   test file, which imports all of the program's other modules, directly
   or not: they are all loaded, and a global of no loaded module is none
   of the program's.  */

static bool
whole_program_loaded ()
{
  return comp.current && (comp.current->path == "main" || flag_v_test);
}

/* Find the globals of the program's modules that are not loaded.  */

static void
scan_program ()
{
  if (!program_globals)
    {
      program_globals = new std::map<std::string, std::vector<std::string> >;
      std::set<std::string> seen;
      /* The modules that are loaded are known already.  */
      for (auto &kv : comp.modules)
	if (!kv.second->dir.empty ())
	  seen.insert (real_dir (kv.second->dir));
      for (size_t i = 1; i < comp.search_dirs.size (); i++)
	if (!comp.lib_dirs[i])
	  scan_program_globals (comp.search_dirs[i], "", seen, 0);
      if (!comp.search_dirs.empty () && !comp.lib_dirs[0])
	scan_program_globals (comp.search_dirs[0], "", seen, 0);
    }
}

/* Whether a module of the program, loaded or not, declares the global
   NAME.  */

bool
program_declares_global (const std::string &name)
{
  for (auto *m : comp.module_order)
    if (m->globals.count (name))
      return true;
  if (comp.current && comp.current->globals.count (name))
    return true;
  if (whole_program_loaded ())
    return false;
  scan_program ();
  return program_globals->count (name) != 0;
}

/* Load the module of the program that declares the global NAME, when no
   module that is loaded does, and return it, or null.  */

Module *
load_module_declaring_global (const std::string &name, location_t loc)
{
  if (whole_program_loaded ())
    return nullptr;
  scan_program ();
  auto it = program_globals->find (name);
  if (it == program_globals->end ())
    return nullptr;
  for (auto &path : it->second)
    {
      Module *m = load_module (path, loc);
      if (m && m->globals.count (name))
	return m;
    }
  return nullptr;
}

/* Set up the module being compiled from the files on the command line.  */

static Module *
setup_current_module (unsigned n, const char **names)
{
  std::vector<FileUnit *> files;
  for (unsigned i = 0; i < n; i++)
    {
      FileUnit *fu = parse_one_file (names[i]);
      if (fu)
	files.push_back (fu);
    }
  if (files.empty ())
    return nullptr;
  std::string modname = files[0]->module_name;
  for (auto *fu : files)
    if (fu->module_name != modname)
      {
	error_at (fu->module_loc,
		  "all files compiled together must belong to one module: "
		  "%qs declares module %qs, but %qs declares %qs",
		  fu->path.c_str (), fu->module_name.c_str (),
		  files[0]->path.c_str (), modname.c_str ());
	return nullptr;
      }
  /* The module path of the current module: its name, or the name given
     by -D vmodule=a.b.c for nested modules.  */
  std::string path = modname;
  auto it = opts.defines.find ("vmodule_path");
  if (it != opts.defines.end ())
    path = it->second;
  if (comp.modules.count (path))
    {
      Module *existing = comp.modules[path];
      if (existing != comp.builtin || modname != "builtin")
	{
	  error ("module %qs imports itself", path.c_str ());
	  return nullptr;
	}
    }
  Module *m = new_module (path);
  m->is_current = true;
  m->dir = dir_of (files[0]->path);
  m->loading = true;
  /* A module of the V library is compiled into libv.  */
  {
    std::string rd = real_dir (m->dir);
    for (size_t i = 0; i < comp.search_dirs.size (); i++)
      if (comp.lib_dirs[i])
	{
	  std::string ld = real_dir (comp.search_dirs[i]) + "/";
	  if (rd.compare (0, ld.size (), ld) == 0)
	    m->is_vlib = true;
	}
  }
  for (auto *fu : files)
    {
      fu->mod = m;
      if (find_attr (fu->module_attrs, "strict_map_index"))
	m->strict_map_index = true;
      m->files.push_back (fu);
    }
  return m;
}

Module *setup_script (Module *m);

/* Whether TEXT has the identifier NAME, followed by a dot if DOT.  */

static bool
mentions (const std::string &text, const std::string &name, bool dot)
{
  for (size_t pos = text.find (name); pos != std::string::npos;
       pos = text.find (name, pos + 1))
    {
      if (pos > 0 && (ISALNUM (text[pos - 1]) || text[pos - 1] == '_'
		      || text[pos - 1] == '.'))
	continue;
      size_t end = pos + name.size ();
      if (dot ? end < text.size () && text[end] == '.'
	      : end >= text.size () || !(ISALNUM (text[end]) || text[end] == '_'))
	return true;
    }
  return false;
}

/* Warn, as the official V compiler does, about the modules that a file of
   the module being compiled imports without using them: whose names it
   does not use to refer to anything, and none of whose imported symbols
   it uses.  */

static void
warn_unused_imports (Module *m)
{
  if (m->is_vlib)
    return;
  for (auto *fu : m->files)
    {
      std::string text, rest;
      if (!read_file (fu->path, text))
	continue;
      /* Leave the import lines out.  */
      size_t start = 0;
      while (start < text.size ())
	{
	  size_t nl = text.find ('\n', start);
	  if (nl == std::string::npos)
	    nl = text.size ();
	  size_t b = start;
	  while (b < nl && (text[b] == ' ' || text[b] == '\t'))
	    b++;
	  if (text.compare (b, 7, "import ") != 0)
	    rest.append (text, start, nl - start).append ("\n");
	  start = nl + 1;
	}
      for (auto &imp : fu->imports)
	{
	  if (imp.alias == "_" || imp.alias.empty () || imp.all_symbols)
	    continue;
	  bool used = mentions (rest, imp.alias, true);
	  for (auto &sym : imp.symbols)
	    used |= mentions (rest, sym, false);
	  if (!used)
	    warning_at (imp.loc, 0, "module %qs is imported but never used; "
			"use %<import %s as _%> to silence this warning, or "
			"remove the unused import line", imp.path.c_str (),
			imp.path.c_str ());
	}
    }
}

/* The attributes that the official V compiler knows (its
   builtin_attribute_names), and those that gvc consumes besides.  */

static const char *const known_attribute_names[] = {
  "_allow_multiple_values", "_constructor", "_destructor", "_linker_section",
  "_naked", "_pack", "_packed", "alias", "aligned", "application",
  "assert_continues", "attribute", "autostr", "before_vinit", "c", "c_anon",
  "c_extern", "callconv", "cbor", "cbor_rename_all", "cinit", "cold",
  "comment", "comptime", "connect", "console", "context_specific", "default",
  "delete", "deprecated", "deprecated_after", "description",
  "direct_array_access", "doc", "email", "env", "example", "explicit",
  "export", "fkey", "flag", "footer", "freed", "generated", "generic", "get",
  "has_default", "has_globals", "head", "heap", "host", "ignore",
  "ignore_overflow", "immutable", "implicit", "index", "inject", "inline",
  "inner", "json", "json_as_number", "json_null", "keep_args_alive", "len_of",
  "live", "long", "manualfree", "markused", "max", "min", "minify", "must_use",
  "naked", "name", "no_profile", "no_send", "no_sync", "no_trace", "noalloc",
  "nocopy", "noescape", "noinit", "noinline", "non_exhaustive", "nonnull",
  "noreturn", "offset", "omitempty", "only", "optional", "options", "packed",
  "params", "patch", "pb", "post", "primary", "private", "put", "raw",
  "references", "repeatable", "repeats", "required", "returns_borrowed",
  "returns_owned",
  "secret", "section", "send", "serial", "serialize", "short", "size", "skip",
  "soa", "spawn_stack", "sql", "sql_insert_only", "sql_select", "sql_type",
  "str", "strict_map_index", "sumtype_to", "sync", "table", "tail", "toml",
  "trace", "translated", "trusted", "typedef", "union", "unique", "unique_key",
  "unsafe", "unscoped", "version", "wasm_import_namespace", "weak", "xdoc",
  nullptr
};

static bool
is_bare_ident (const std::string &s)
{
  if (s.empty () || ISDIGIT (s[0]))
    return false;
  for (char c : s)
    if (!ISALNUM (c) && c != '_')
      return false;
  return true;
}

/* Whether NAME, as an attribute in the file FU of the module M, names a
   schema that @[attribute] declares: a struct of M, or of the module that
   a qualified name's prefix imports.  */

static StructDecl *
attribute_schema_decl (Module *m, FileUnit *fu, const std::string &name,
		       Module **in_out = nullptr)
{
  Module *in = m;
  std::string n = name;
  size_t dot = name.rfind ('.');
  if (dot != std::string::npos)
    {
      FileScope &fs = file_scope (fu);
      auto it = fs.aliases.find (name.substr (0, dot));
      if (it == fs.aliases.end ())
	return nullptr;
      in = it->second;
      n = name.substr (dot + 1);
    }
  for (auto *f : in->files)
    for (auto *d : f->decls)
      if (d->kind == D_STRUCT && d->name == n
	  && find_attr (d->attrs, "attribute"))
	{
	  if (in_out)
	    *in_out = in;
	  return static_cast<StructDecl *> (d);
	}
  return nullptr;
}

bool
attribute_schema (Module *m, FileUnit *fu, const std::string &name)
{
  return attribute_schema_decl (m, fu, name) != nullptr;
}

/* What a field of type T of a schema of the module IN takes: 's' a
   string, 'i' an integer, 'b' a bool, 'e' a value of the enum *EN, or 0
   for another type.  */

static char
schema_field_kind (TypeRef *t, Module *in, EnumDecl **en, int depth = 0)
{
  if (!t || t->kind != TR_NAME || !t->args.empty () || depth > 8)
    return 0;
  static const char *const ints[] = {
    "i8", "i16", "i32", "int", "i64", "u8", "u16", "u32", "u64", "uint",
    "rune", "byte", "isize", "usize", NULL
  };
  if (t->mod.empty ())
    {
      if (t->name == "string")
	return 's';
      if (t->name == "bool")
	return 'b';
      for (int i = 0; ints[i]; i++)
	if (t->name == ints[i])
	  return 'i';
    }
  if (!t->mod.empty ())
    return 0;
  for (auto *f : in->files)
    for (auto *d : f->decls)
      if (d->name == t->name)
	{
	  if (d->kind == D_ENUM)
	    {
	      *en = static_cast<EnumDecl *> (d);
	      return 'e';
	    }
	  if (d->kind == D_TYPE)
	    {
	      TypeDecl *td = static_cast<TypeDecl *> (d);
	      if (!td->is_sum && td->variants.size () == 1)
		return schema_field_kind (td->variants[0], in, en, depth + 1);
	    }
	}
  return 0;
}

/* As the official V compiler does, check the uses of attribute schemas:
   their arguments, bound to the schema's fields by position and by name,
   and that a schema that is not repeatable is used once.  */

static void
check_schema_uses (Module *m, FileUnit *fu, const Attrs &attrs)
{
  std::set<StructDecl *> used;
  for (auto &a : attrs)
    {
      if (a.name_is_string)
	continue;
      Module *in = m;
      StructDecl *sd = attribute_schema_decl (m, fu, a.name, &in);
      if (!sd)
	continue;
      const char *an = a.name.c_str ();
      if (!used.insert (sd).second && !find_attr (sd->attrs, "repeatable"))
	{
	  error_at (a.loc, "duplicate attribute %qs", an);
	  continue;
	}
      std::vector<AttrArg> args = attr_args (a);
      size_t npos = 0;
      for (auto &x : args)
	if (x.key.empty ())
	  npos++;
      if (npos > sd->fields.size ())
	{
	  error_at (a.loc, "attribute %qs expects %u positional arguments, "
		    "got %u positional arguments", an,
		    (unsigned) sd->fields.size (), (unsigned) npos);
	  continue;
	}
      /* The argument of each field.  */
      std::vector<const AttrArg *> bound (sd->fields.size (), nullptr);
      size_t pi = 0;
      bool bad = false;
      for (auto &x : args)
	{
	  size_t k = 0;
	  if (x.key.empty ())
	    k = pi++;
	  else
	    {
	      while (k < sd->fields.size () && sd->fields[k].name != x.key)
		k++;
	      if (k == sd->fields.size ())
		{
		  error_at (x.loc, "unknown field %qs in attribute %qs",
			    x.key.c_str (), an);
		  bad = true;
		  continue;
		}
	    }
	  if (bound[k])
	    {
	      error_at (x.loc, "duplicate field %qs in attribute %qs",
			sd->fields[k].name.c_str (), an);
	      bad = true;
	      continue;
	    }
	  bound[k] = &x;
	}
      if (bad)
	continue;
      for (size_t k = 0; k < sd->fields.size (); k++)
	{
	  const FieldDecl &f = sd->fields[k];
	  if (!bound[k])
	    {
	      error_at (a.loc, "attribute %qs is missing field %qs", an,
			f.name.c_str ());
	      continue;
	    }
	  const AttrArg &x = *bound[k];
	  EnumDecl *en = nullptr;
	  char want = schema_field_kind (f.type, in, &en);
	  std::string shown = x.kind == 'e' ? "." + x.text : x.text;
	  if (want == 's' && x.kind != 's')
	    error_at (x.loc, "field %qs in attribute %qs expects a string, "
		      "got %qs", f.name.c_str (), an, shown.c_str ());
	  else if (want == 'i' && x.kind != 'i')
	    error_at (x.loc, "field %qs in attribute %qs expects an integer, "
		      "got %qs", f.name.c_str (), an, shown.c_str ());
	  else if (want == 'b' && x.kind != 'b')
	    error_at (x.loc, "field %qs in attribute %qs expects a %<bool%>, "
		      "got %qs", f.name.c_str (), an, shown.c_str ());
	  else if (want == 'e')
	    {
	      bool found = false;
	      for (auto &ef : en->fields)
		found |= ef.name == x.text;
	      if (x.kind != 'e' || !found)
		error_at (x.loc, "%qs is not a value of enum %qs",
			  shown.c_str (), en->name.c_str ());
	    }
	}
    }
}

/* As the official V compiler does, warn about the attributes that neither
   the compiler nor a schema validates: unvalidated attributes are
   deprecated.  */

static void
warn_unknown_attrs (Module *m, FileUnit *fu, const Attrs &attrs)
{
  for (auto &a : attrs)
    {
      if (a.name_is_string || a.name == "if"
	  || !is_bare_ident (a.name.substr (a.name.rfind ('.') + 1)))
	continue;
      bool known = false;
      for (const char *const *k = known_attribute_names; *k; k++)
	if (a.name == *k)
	  known = true;
      /* Those that only gvc consumes are unknown to the official V
	 compiler.  */
      if (flag_v_issue_compatible
	  && (a.name == "before_vinit" || a.name == "cold"))
	known = false;
      if (known || attribute_schema (m, fu, a.name))
	continue;
      warning_at (a.loc, OPT_Wattributes, "unknown attribute %qs; "
		  "unvalidated attributes are deprecated: declare a schema "
		  "with %<@[attribute]%> or drop the attribute",
		  a.name.c_str ());
    }
}

void
collect_current_module (Module *m)
{
  setup_script (m);
  if (comp.builtin && m != comp.builtin)
    m->deps.push_back (comp.builtin);
  load_imports (m);
  m->loading = false;
  for (auto *fu : m->files)
    build_file_scope (fu);
  warn_unused_imports (m);
  /* Imports of deprecated modules, and @[deprecated_after] without
     @[deprecated].  */
  for (auto *fu : m->files)
    {
      for (auto &imp : fu->imports)
	{
	  auto it = comp.modules.find (imp.path);
	  if (it == comp.modules.end () || it->second == m)
	    continue;
	  for (auto *dfu : it->second->files)
	    if (find_attr (dfu->module_attrs, "deprecated"))
	      {
		report_deprecation (imp.loc, "module", imp.path,
				    dfu->module_attrs);
		break;
	      }
	}
      check_deprecation_attrs (fu->module_attrs);
      for (auto *d : fu->decls)
	{
	  check_deprecation_attrs (d->attrs);
	  if (d->kind == D_FN || d->kind == D_STRUCT || d->kind == D_ENUM
	      || d->kind == D_INTERFACE)
	    {
	      warn_unknown_attrs (m, fu, d->attrs);
	      check_schema_uses (m, fu, d->attrs);
	    }
	  if (d->kind == D_STRUCT)
	    {
	      /* As with the official compiler, the fields of a schema take
		 no defaults: each use gives each of them.  */
	      bool schema = find_attr (d->attrs, "attribute") != nullptr;
	      for (auto &f : static_cast<StructDecl *> (d)->fields)
		{
		  check_deprecation_attrs (f.attrs);
		  warn_unknown_attrs (m, fu, f.attrs);
		  check_schema_uses (m, fu, f.attrs);
		  if (schema && f.def)
		    error_at (f.loc, "attribute schema field %<%s.%s%> cannot "
			      "have a default value", d->name.c_str (),
			      f.name.c_str ());
		}
	    }
	  if (d->kind == D_ENUM)
	    for (auto &f : static_cast<EnumDecl *> (d)->fields)
	      {
		warn_unknown_attrs (m, fu, f.attrs);
		check_schema_uses (m, fu, f.attrs);
	      }
	}
    }
  collect_pass1 (m);
  collect_pass2 (m);
  comp.module_order.push_back (m);
}

Module *
start_compilation (unsigned n, const char **names)
{
  std::string root = n > 0 ? dir_of (names[0]) : std::string (".");
  init_search_dirs (root);
  /* Peek at the module name of the first file: compiling the builtin
     module itself is special.  */
  Module *cur = setup_current_module (n, names);
  if (!cur)
    return nullptr;
  comp.current = cur;
  if (cur->path == "builtin")
    {
      comp.builtin = cur;
      collect_current_module (cur);
    }
  else
    {
      comp.builtin = load_module ("builtin", UNKNOWN_LOCATION);
      collect_current_module (cur);
    }
  return cur;
}

/* ---------------------------------------------------------------------
   Declaration collection.  */

/* The name that qualifies the types of module M in their names: the last
   part of its path, as the official compiler prints them, `inner.Entry`
   for a type of `outer.inner`.  */

static std::string
type_qualifier (Module *m)
{
  size_t dot = m->path.rfind ('.');
  return dot == std::string::npos ? m->path : m->path.substr (dot + 1);
}

static VType *
new_named_type (TypeKind k, Decl *d, Module *m)
{
  VType *t = new VType ();
  t->kind = k;
  t->decl = d;
  t->mod = m;
  bool show_mod = m && m->path != "main" && m->path != "builtin";
  t->name = show_mod ? type_qualifier (m) + "." + d->name : d->name;
  t->cname = (m && !m->cprefix.empty () ? m->cprefix + "__" : "") + d->name;
  return t;
}

/* Single capital letters name the type parameters of generic
   declarations, so V reserves them: a sum type, interface or enum
   cannot use one (a struct can).  */

static void
reserved_generic_name (Decl *d)
{
  if (d->name.size () == 1 && d->name[0] >= 'A' && d->name[0] <= 'Z')
    error_at (d->loc, "single letter capital names are reserved for "
	      "generic template types");
}

static void
collect_pass1 (Module *m)
{
  if (m->collected)
    return;
  m->collected = true;
  for (auto *fu : m->files)
    for (auto *d : fu->decls)
      {
	d->mod = m;
	d->file = fu;
	switch (d->kind)
	  {
	  case D_STRUCT:
	    {
	      StructDecl *sd = static_cast<StructDecl *> (d);
	      VType *t = new_named_type (TK_STRUCT, d, m);
	      t->st = new StructInfo ();
	      t->st->is_union = sd->is_union;
	      if (sd->is_c)
		{
		  t->is_c = true;
		  t->name = "C." + d->name;
		  t->cname = d->name;
		  auto it = comp.c_types.find (d->name);
		  if (it != comp.c_types.end ()
		      && it->second->decl
		      && !static_cast<StructDecl *> (it->second->decl)
			    ->fields.empty ())
		    break;
		  if (it != comp.c_types.end () && !it->second->decl)
		    {
		      /* Complete an implicitly created opaque C type.  */
		      it->second->decl = d;
		      it->second->mod = m;
		      break;
		    }
		  comp.c_types[d->name] = t;
		  break;
		}
	      if (!sd->generic_params.empty ())
		{
		  t->is_generic_template = true;
		  t->generic_params = sd->generic_params;
		}
	      if (m->types.count (d->name))
		error_at (d->loc, "redefinition of type %qs", d->name.c_str ());
	      m->types[d->name] = t;
	      if (m->path == "builtin")
		{
		  if (d->name == "Error")
		    bt.error_struct = t;
		  else if (d->name == "array")
		    bt.array_struct = t;
		}
	      break;
	    }
	  case D_ENUM:
	    {
	      if (static_cast<EnumDecl *> (d)->fields.empty ())
		error_at (d->loc, "enum cannot be empty");
	      reserved_generic_name (d);
	      VType *t = new_named_type (TK_ENUM, d, m);
	      t->en = new EnumInfo ();
	      t->en->is_flag = find_attr (d->attrs, "flag") != nullptr;
	      if (m->types.count (d->name))
		error_at (d->loc, "redefinition of type %qs", d->name.c_str ());
	      m->types[d->name] = t;
	      if (m->path == "builtin" && d->name == "ArrayFlags")
		bt.array_flags = t;
	      break;
	    }
	  case D_TYPE:
	    {
	      TypeDecl *td = static_cast<TypeDecl *> (d);
	      if (td->is_sum && !td->is_c)
		reserved_generic_name (d);
	      VType *t = new_named_type (td->is_sum ? TK_SUM : TK_ALIAS, d, m);
	      if (!td->generic_params.empty ())
		{
		  t->is_generic_template = true;
		  t->generic_params = td->generic_params;
		}
	      if (td->is_c)
		{
		  t->is_c = true;
		  t->name = "C." + d->name;
		  t->cname = d->name;
		  comp.c_types[d->name] = t;
		  break;
		}
	      if (m->types.count (d->name))
		error_at (d->loc, "redefinition of type %qs", d->name.c_str ());
	      m->types[d->name] = t;
	      break;
	    }
	  case D_INTERFACE:
	    {
	      InterfaceDecl *id = static_cast<InterfaceDecl *> (d);
	      reserved_generic_name (d);
	      VType *t = new_named_type (TK_IFACE, d, m);
	      t->iface = new IfaceInfo ();
	      if (!id->generic_params.empty ())
		{
		  t->is_generic_template = true;
		  t->generic_params = id->generic_params;
		}
	      if (m->types.count (d->name))
		error_at (d->loc, "redefinition of type %qs", d->name.c_str ());
	      m->types[d->name] = t;
	      if (m->path == "builtin" && d->name == "IError")
		bt.ierror = t;
	      break;
	    }
	  case D_CONST:
	    {
	      ConstInfo *c = new ConstInfo ();
	      c->decl = static_cast<ConstDecl *> (d);
	      c->mod = m;
	      if (reserved_type_name (d->name))
		error_at (d->loc, "invalid use of reserved type %qs as a const "
			  "name", d->name.c_str ());
	      if (m->consts.count (d->name))
		error_at (d->loc, "redefinition of constant %qs",
			  d->name.c_str ());
	      else if (m->globals.count (d->name))
		error_at (d->loc, "duplicate global and const %qs",
			  d->name.c_str ());
	      m->consts[d->name] = c;
	      break;
	    }
	  case D_GLOBAL:
	    {
	      GlobalInfo *g = new GlobalInfo ();
	      g->decl = static_cast<GlobalDecl *> (d);
	      g->mod = m;
	      g->is_c_extern = find_attr (d->attrs, "c_extern") != nullptr;
	      if (reserved_type_name (d->name, true))
		error_at (d->loc, "invalid use of reserved type %qs as a global "
			  "name", d->name.c_str ());
	      if (d->name != "_" && !g->is_c_extern
		  && m->globals.count (d->name)
		  && !m->globals[d->name]->is_c_extern)
		error_at (d->loc, "redefinition of global %qs",
			  d->name.c_str ());
	      else if (m->consts.count (d->name))
		error_at (d->loc, "duplicate global and const %qs",
			  d->name.c_str ());
	      m->globals[d->name] = g;
	      if (g->is_c_extern)
		comp.c_globals[d->name] = g;
	      break;
	    }
	  case D_FN:
	    break;
	  }
      }
}

bool
reserved_type_name (const std::string &name, bool global)
{
  static const std::set<std::string> local
    = { "bool", "char", "i8", "i16", "i32", "int", "i64", "u8", "u16",
	"u32", "u64", "f32", "f64", "map", "string", "rune", "thread",
	"uint", "isize", "voidptr" };
  static const std::set<std::string> globals
    = { "int", "i8", "i16", "i32", "i64", "i128", "u8", "u16", "u32",
	"u64", "u128", "f32", "f64", "bool", "string", "rune", "char",
	"voidptr", "charptr", "byteptr", "uint", "usize", "isize", "array",
	"map", "any" };
  return (global ? globals : local).count (name) != 0;
}

/* The declaration of the C function NAME that code of module M calls: its
   own declaration, or else the builtin module's, or else the first one
   that a module made.  */

FnInfo *
find_c_fn (Module *m, const std::string &name)
{
  for (Module *d : { m, comp.builtin })
    if (d)
      {
	auto it = d->c_fns.find (name);
	if (it != d->c_fns.end ())
	  return it->second;
      }
  auto it = comp.c_fns.find (name);
  return it == comp.c_fns.end () ? nullptr : it->second;
}

/* The names of operators in the symbols of their overloads, which the
   official V compiler gives them.  */

static std::string
operator_symbol_name (const std::string &op)
{
  static const struct { const char *op; const char *name; } ops[] = {
    { "+", "plus" }, { "-", "minus" }, { "*", "mul" }, { "/", "div" },
    { "%", "mod" }, { "**", "pow" }, { "<", "lt" }, { ">", "gt" },
    { "<=", "le" }, { ">=", "ge" }, { "==", "eq" }, { "!=", "ne" },
    { "&", "and" }, { "|", "or" }, { "^", "xor" }, { "<<", "left_shift" },
    { ">>", "right_shift" }, { "[]", "op_index" }, { "[]=", "op_index_set" },
  };
  for (auto &o : ops)
    if (op == o.op)
      return o.name;
  return "op";
}

/* In the names of generic instances, a type argument that C reserves, as a
   bare int or bool is, takes a v_ prefix, as the official V compiler's
   c_name gives it (vlib/v/gen/c/naming).  */

static const char *const c_reserved_names[] = {
  "auto", "break", "bool", "case", "char", "asm", "const", "continue",
  "default", "do", "double", "else", "enum", "extern", "float", "for",
  "goto", "if", "inline", "int", "long", "register", "restrict", "return",
  "short", "signed", "sizeof", "static", "struct", "switch", "typedef",
  "false", "typeof", "stdin", "stderr", "stdout", "true", "union",
  "unsigned", "void", "volatile", "while", "complex", "near", "far",
  "pascal", "cdecl", "small", "hyper", "min", "max", "h_addr", "s6_addr",
  "s_addr", "s_host", "s_net", "s_imp", "s_impno", "s_lh", "unix", "linux", nullptr
};

std::string
type_arg_symbol_name (const std::string &n)
{
  for (const char *const *k = c_reserved_names; *k; k++)
    if (n == *k)
      return "v_" + n;
  return n;
}

/* The prefix of the symbols of the module M.  */

static std::string
symbol_prefix (Module *m)
{
  return !m || m->cprefix.empty () ? "" : m->cprefix + "__";
}

/* The name of the type T in the names of generic instances.  */

std::string
symbol_type_name (VType *t)
{
  switch (t->kind)
    {
    case TK_PTR:
      return "ptr_" + symbol_type_name (t->elem);
    case TK_ARRAY:
      return "Array_" + symbol_type_name (t->elem);
    case TK_FIXED:
      return symbol_type_name (t->elem) + "_" + std::to_string (t->len);
    case TK_MAP:
      return "Map_" + symbol_type_name (t->elem) + "_"
	     + symbol_type_name (t->elem2);
    default:
      break;
    }
  if (t->generic_of)
    {
      std::string s = symbol_type_name (t->generic_of);
      for (auto *a : t->elems)
	s += "_" + symbol_type_name (a);
      return s;
    }
  if (t->decl && !t->is_c
      && (t->kind == TK_STRUCT || t->kind == TK_ENUM || t->kind == TK_ALIAS
	  || t->kind == TK_SUM || t->kind == TK_IFACE))
    return symbol_prefix (t->mod) + t->decl->name;
  return t->cname;
}

/* Whether the function or method that is not generic, or the one that F is an
   instance of, has the symbol SYM in its module.  */

static bool
declared_symbol_p (Module *m, const std::string &sym)
{
  static std::map<Module *, std::pair<size_t, std::set<std::string> > > known;
  if (!m)
    return false;
  auto &k = known[m];
  if (k.first != m->all_fns.size ())
    {
      k.first = m->all_fns.size ();
      k.second.clear ();
      for (FnInfo *f : m->all_fns)
	if (!f->is_generic)
	  k.second.insert (f->symbol);
    }
  return k.second.count (sym) != 0;
}

/* Name of a type as it appears in method symbols.  */

static std::string
receiver_symbol_name (VType *t)
{
  if (t->kind == TK_STRUCT || t->kind == TK_ENUM || t->kind == TK_ALIAS
      || t->kind == TK_SUM || t->kind == TK_IFACE)
    {
      if (t->decl)
	return t->decl->name;
    }
  return t->cname;
}

/* The index of NAME among the type parameters that the receiver
   pattern of F binds, or -1.  */

static int
receiver_param_index (const FnInfo *f, const std::string &name)
{
  for (size_t i = 0; i < f->n_recv_generics && i < f->generic_params.size ();
       i++)
    if (f->generic_params[i] == name)
      return (int) i;
  return -1;
}

/* Whether receiver patterns A of FA and B of FB are the same, but for
   the names of their type parameters.  */

static bool
same_pattern_ref (TypeRef *a, const FnInfo *fa, TypeRef *b,
		  const FnInfo *fb)
{
  if (!a || !b)
    return a == b;
  if (a->kind != b->kind)
    return false;
  if (a->kind == TR_NAME && a->mod.empty () && b->mod.empty ()
      && a->args.empty () && b->args.empty ())
    {
      int ia = receiver_param_index (fa, a->name);
      int ib = receiver_param_index (fb, b->name);
      if (ia >= 0 || ib >= 0)
	return ia == ib;
    }
  if (a->mod != b->mod || a->name != b->name
      || a->args.size () != b->args.size ())
    return false;
  /* Sizes of fixed arrays are told apart only where both are numbers.  */
  if (a->size || b->size)
    {
      if (!a->size || !b->size || a->size->kind != E_INT
	  || b->size->kind != E_INT || a->size->name != b->size->name)
	return false;
    }
  if (a->sig || b->sig || a->anon || b->anon)
    return false;
  for (size_t i = 0; i < a->args.size (); i++)
    if (!same_pattern_ref (a->args[i], fa, b->args[i], fb))
      return false;
  return same_pattern_ref (a->elem, fa, b->elem, fb)
	 && same_pattern_ref (a->elem2, fa, b->elem2, fb);
}

/* Whether methods A and B have the same receiver pattern, or both plain
   generic receivers.  */

static bool
same_receiver_pattern (const FnInfo *a, const FnInfo *b)
{
  if (a->structured_recv != b->structured_recv)
    return false;
  if (!a->structured_recv)
    return true;
  TypeRef *ra = a->decl->receiver.type, *rb = b->decl->receiver.type;
  while (ra && ra->kind == TR_PTR)
    ra = ra->elem;
  while (rb && rb->kind == TR_PTR)
    rb = rb->elem;
  return same_pattern_ref (ra, a, rb, b);
}

static void
register_fn (Module *m, FnDecl *fd)
{
  FnInfo *f = new FnInfo ();
  f->decl = fd;
  f->mod = m;
  f->name = fd->name;
  f->is_c = fd->is_c;
  f->generic_params = fd->generic_params;
  f->is_generic = !fd->generic_params.empty ();
  f->emit_body = m->is_current && fd->body != nullptr;
  const std::string pre = symbol_prefix (m);
  const Attr *exp = find_attr (fd->attrs, "export");
  if (exp && f->emit_body && !find_attr (fd->attrs, "unsafe"))
    check_export_name (exp->arg, fd->loc);
  if (fd->is_c)
    {
      f->symbol = fd->name;
      f->emit_body = false;
      if (!m->c_fns.count (fd->name))
	m->c_fns[fd->name] = f;
      if (!comp.c_fns.count (fd->name))
	comp.c_fns[fd->name] = f;
      m->all_fns.push_back (f);
      return;
    }
  if (fd->is_method)
    {
      if (!fd->generic_params.empty ())
	comp.generic_methods.insert (fd->name);
      TypeCtx ctx;
      ctx.mod = m;
      ctx.file = fd->file;
      /* Generic receivers: Foo[T].  */
      std::map<std::string, VType *> recv_subst;
      TypeRef *rt = fd->receiver.type;
      while (rt && rt->kind == TR_PTR)
	rt = rt->elem;
      if (rt && rt->kind == TR_NAME && !rt->args.empty ())
	{
	  /* The type parameters of the receiver, also inside structured
	     patterns: Expect[[]T], Expect[map[K]V].  */
	  std::vector<std::string> found;
	  /* As V's documentation has it, the type parameters of a generic
	     declaration take precedence over types of their names.  */
	  std::vector<std::string> declared;
	  if (VType *bt_ = lookup_type_name (rt->mod, rt->name, ctx, rt->loc,
					     true))
	    if (bt_->is_generic_template)
	      declared = bt_->generic_params;
	  auto declared_p = [&] (const std::string &n) {
	    for (auto &d : declared)
	      if (d == n)
		return true;
	    return false;
	  };
	  std::function<void (TypeRef *)> collect = [&] (TypeRef *a) {
	    if (!a)
	      return;
	    if (a->kind == TR_NAME && a->mod.empty () && a->args.empty ()
		&& a->name.size () <= 2 && a->name[0] >= 'A'
		&& a->name[0] <= 'Z'
		&& (declared_p (a->name)
		    || !lookup_type_name ("", a->name, ctx, a->loc, true)))
	      {
		for (auto &g : found)
		  if (g == a->name)
		    return;
		found.push_back (a->name);
		return;
	      }
	    for (auto *x : a->args)
	      collect (x);
	    collect (a->elem);
	    collect (a->elem2);
	  };
	  for (auto *a : rt->args)
	    {
	      collect (a);
	      if (!(a->kind == TR_NAME && a->args.empty ()))
		f->structured_recv = true;
	    }
	  f->n_recv_generics = found.size ();
	  for (size_t i = found.size (); i-- > 0;)
	    {
	      const std::string &n = found[i];
	      recv_subst[n] = generic_param_type (n);
	      bool have = false;
	      for (auto &g : f->generic_params)
		if (g == n)
		  have = true;
	      if (!have)
		f->generic_params.insert (f->generic_params.begin (), n);
	    }
	}
      VType *recv = nullptr;
      if (rt && rt->kind == TR_NAME && !rt->args.empty ())
	{
	  /* Register on the template.  */
	  TypeRef tmp = *rt;
	  tmp.args.clear ();
	  recv = lookup_type_name (tmp.mod, tmp.name, ctx, rt->loc, true);
	  if (recv && !recv->is_generic_template)
	    recv = resolve_type (rt, ctx);
	}
      else
	{
	  ctx.subst = &recv_subst;
	  recv = rt ? resolve_type (rt, ctx) : nullptr;
	}
      if (!recv || is_error (recv))
	return;
      if (!f->generic_params.empty ())
	f->is_generic = true;
      if (recv->kind == TK_PTR)
	recv = recv->elem;
      std::string tname = receiver_symbol_name (recv);
      std::string mpre = recv->mod ? symbol_prefix (recv->mod) : pre;
      /* Each module may declare a C struct and methods of it, also beside
	 an alias of the same name.  */
      if (recv->is_c && recv->kind == TK_STRUCT)
	{
	  mpre = pre;
	  tname = "C__" + tname;
	}
      if (recv->kind != TK_STRUCT && recv->kind != TK_ENUM
	  && recv->kind != TK_ALIAS && recv->kind != TK_SUM
	  && recv->kind != TK_IFACE)
	mpre = pre;
      /* As with the official compiler, an operator changes none of its
	 operands, but for an index.  */
      if (fd->is_operator && fd->name[0] != '[')
	{
	  if (fd->receiver.is_mut)
	    error_at (fd->receiver.loc, "receiver cannot be %<mut%> for "
		      "operator overloading");
	  for (auto &p : fd->sig.params)
	    if (p.is_mut)
	      error_at (p.loc, "argument cannot be %<mut%> for operator "
			"overloading");
	}
      /* As with the official compiler, the methods of enums take one
	 underscore, and operator overloads an internal prefix.  */
      f->sym_base = (fd->is_operator ? "__internal_symbol_op_" : "") + mpre
		    + tname;
      f->sym_sep = recv->kind == TK_ENUM && !fd->is_operator ? "_" : "__";
      f->sym_method = fd->is_operator ? operator_symbol_name (fd->name)
				      : symbol_part (fd->name);
      f->v_symbol = f->sym_base + f->sym_sep + f->sym_method;
      f->symbol = exp ? exp->arg : f->v_symbol;
      f->recv = recv;
      if (recv->methods.count (fd->name) && !recv->is_c)
	{
	  FnInfo *prev = recv->methods[fd->name];
	  /* Methods of the same name for other receiver patterns of a
	     generic type, as V's documentation has it: a concrete receiver
	     first, then a structured pattern, then the plain one.  */
	  if (prev->decl && prev->decl->body && fd->body
	      && recv->is_generic_template
	      && (prev->structured_recv || f->structured_recv
		  || !prev->recv_alts.empty ()))
	    {
	      FnInfo *same = same_receiver_pattern (prev, f) ? prev : nullptr;
	      for (auto *a : prev->recv_alts)
		if (!same && same_receiver_pattern (a, f))
		  same = a;
	      if (!same)
		{
		  prev->recv_alts.push_back (f);
		  m->all_fns.push_back (f);
		  return;
		}
	      /* The official compiler takes the first of two methods for
		 the same structured pattern but for the names of its type
		 parameters.  */
	      if (same->structured_recv && same->n_recv_generics > 0)
		{
		  stricter_rule (fd->loc, Upstream::none,
				 "duplicate method %qs on type %qs",
				 fd->name.c_str (), recv->name.c_str ());
		  return;
		}
	    }
	  if (prev->decl && prev->decl->body && fd->body)
	    error_at (fd->loc, "duplicate method %qs on type %qs",
		      fd->name.c_str (), recv->name.c_str ());
	  if (prev->decl && prev->decl->body && !fd->body)
	    {
	      m->all_fns.push_back (f);
	      return;
	    }
	}
      if (recv->is_c && recv->methods.count (fd->name))
	recv->methods[fd->name]->recv_alts.push_back (f);
      else
	recv->methods[fd->name] = f;
      m->all_fns.push_back (f);
      return;
    }
  if (!fd->static_type.empty ())
    {
      TypeCtx ctx;
      ctx.mod = m;
      ctx.file = fd->file;
      VType *t = lookup_type_name ("", fd->static_type, ctx, fd->loc);
      if (!t || is_error (t))
	return;
      f->is_static_method = true;
      f->symbol = exp ? exp->arg
		  : pre + receiver_symbol_name (t) + "__static__"
		    + symbol_part (fd->name);
      t->methods["static:" + fd->name] = f;
      m->all_fns.push_back (f);
      return;
    }
  f->v_symbol = pre + symbol_part (fd->name);
  f->symbol = exp ? exp->arg : f->v_symbol;
  /* As with the official V compiler, a function does not have the name
     of a module that its file imports.  */
  if (m->is_current && fd->file && !fd->is_c
      && file_scope (fd->file).aliases.count (fd->name)
      && file_scope (fd->file).aliases[fd->name] != fd->file->mod)
    error_at (fd->loc, "duplicate of an import symbol %qs",
	      fd->name.c_str ());
  if (m->fns.count (fd->name))
    {
      FnInfo *prev = m->fns[fd->name];
      int over = prev->decl->body && fd->body
		 ? source_override (prev->decl->file, fd->file) : 0;
      if (over > 0)
	{
	  /* The definition of the more specific file replaces the
	     other.  */
	  for (size_t i = 0; i < m->all_fns.size (); i++)
	    if (m->all_fns[i] == prev)
	      {
		m->all_fns.erase (m->all_fns.begin () + i);
		break;
	      }
	}
      else
	{
	  if (prev->decl->body && fd->body && over == 0)
	    error_at (fd->loc, "redefinition of function %qs",
		      fd->name.c_str ());
	  if (prev->decl->body)
	    return;
	}
    }
  m->fns[fd->name] = f;
  m->all_fns.push_back (f);
  /* As with the official compiler, only without parameters and a result:
     an `init` or a `cleanup` with them is an ordinary function.  */
  bool bare = !fd->is_method && fd->sig.params.empty () && !fd->sig.ret
	      && fd->generic_params.empty ();
  if (fd->name == "init" && bare)
    m->has_init_fn = true;
  if (fd->name == "cleanup" && bare)
    m->has_cleanup_fn = true;
}

static void
collect_pass2 (Module *m)
{
  if (m->resolved)
    return;
  m->resolved = true;
  for (auto *fu : m->files)
    {
      for (auto *d : fu->decls)
	if (d->kind == D_FN)
	  {
	    /* A function that returns a type only runs while compiling (see
	       v-typefn.cc).  */
	    FnDecl *fd = static_cast<FnDecl *> (d);
	    if (fd->sig.ret && fd->sig.ret->kind == TR_TYPE)
	      {
		if (!find_attr (fd->attrs, "comptime"))
		  error_at (fd->sig.ret->loc, "only %<@[comptime]%> functions "
			    "can return %<type%>");
		else if (fd->is_method || fd->is_c
			 || !fd->static_type.empty ())
		  error_at (fd->sig.ret->loc, "a method cannot return "
			    "%<type%>");
		else if (m->type_fns.count (fd->name)
			 || m->fns.count (fd->name))
		  error_at (fd->loc, "redefinition of function %qs",
			    fd->name.c_str ());
		m->type_fns[fd->name] = fd;
		continue;
	      }
	    register_fn (m, fd);
	  }
      /* Interface methods with bodies are registered like methods.  */
    }
}

/* ---------------------------------------------------------------------
   Type resolution.  */

/* The official compiler does not check the names of type parameters that an
   alias uses without declaring them: `type Maps = [4]map[T]string`.  */
static bool undeclared_params_ok;

VType *
primitive_type (const std::string &n)
{
  static std::map<std::string, VType *> prims;
  if (prims.empty ())
    {
      prims["bool"] = bt.bool_;
      prims["string"] = bt.string;
      prims["i8"] = bt.i8;
      prims["i16"] = bt.i16;
      prims["i32"] = bt.i32;
      prims["i64"] = bt.i64;
      prims["i128"] = bt.i128;
      prims["u8"] = bt.u8;
      prims["byte"] = bt.u8;
      prims["u16"] = bt.u16;
      prims["u32"] = bt.u32;
      prims["u64"] = bt.u64;
      prims["u128"] = bt.u128;
      prims["int"] = bt.int_;
      prims["isize"] = bt.isize;
      prims["uint"] = bt.uint;
      prims["usize"] = bt.uint;
      prims["rune"] = bt.rune;
      prims["char"] = bt.char_;
      prims["f32"] = bt.f32;
      prims["f64"] = bt.f64;
      prims["voidptr"] = bt.voidptr;
      prims["byteptr"] = bt.byteptr;
      prims["charptr"] = bt.charptr;
      prims["int_literal"] = bt.int_lit;
      prims["float_literal"] = bt.float_lit;
      prims["none"] = bt.none;
      prims["void"] = bt.void_;
    }
  auto it = prims.find (n);
  return it == prims.end () ? nullptr : it->second;
}

bool
module_uses_p (Module *a, Module *b)
{
  static std::map<Module *, std::set<Module *> > uses;
  auto it = uses.find (a);
  if (it == uses.end ())
    {
      std::set<Module *> &s = uses[a];
      std::vector<Module *> todo (1, a);
      while (!todo.empty ())
	{
	  Module *m = todo.back ();
	  todo.pop_back ();
	  for (Module *d : m->deps)
	    if (d && s.insert (d).second)
	      todo.push_back (d);
	}
      it = uses.find (a);
    }
  return it->second.count (b) != 0;
}

bool
private_implements_p (Module *of, Module *iface)
{
  return !of || !iface || of == iface || iface == comp.builtin
	 || module_uses_p (of, iface);
}

std::string
modules_known_to (Module *of)
{
  static std::map<Module *, std::string> known;
  auto it = known.find (of);
  if (it != known.end ())
    return it->second;
  std::set<std::string> names;
  names.insert (of->path);
  for (auto &m : comp.modules)
    if (m.second && module_uses_p (of, m.second))
      names.insert (m.second->path);
  std::string s = "\n";
  for (const std::string &n : names)
    s += n + "\n";
  return known[of] = s;
}

bool
check_type_visible (Module *m, VType *t, location_t loc)
{
  if (!t || !t->decl || t->decl->is_pub || t->is_c || !t->mod || !m
      || t->mod == m || m->is_vlib || loc == UNKNOWN_LOCATION)
    return true;
  static std::set<std::pair<location_t, VType *> > reported;
  if (reported.insert (std::make_pair (loc, t)).second)
    error_at (loc, "%s %<%s.%s%> is private",
	      t->kind == TK_ENUM ? "enum" : "type", t->mod->path.c_str (),
	      t->decl->name.c_str ());
  return false;
}

VType *
lookup_type_name (const std::string &mod_alias, const std::string &name,
		  const TypeCtx &ctx, location_t loc, bool quiet)
{
  if (!mod_alias.empty ())
    {
      if (mod_alias == "C")
	{
	  auto it = comp.c_types.find (name);
	  if (it != comp.c_types.end ())
	    return it->second;
	  /* An undeclared C type: create an opaque struct so that pointers
	     to it can be used.  */
	  VType *t = new VType ();
	  t->kind = TK_STRUCT;
	  t->name = "C." + name;
	  t->cname = name;
	  t->is_c = true;
	  t->st = new StructInfo ();
	  t->st->resolved = true;
	  comp.c_types[name] = t;
	  return t;
	}
      Module *m = nullptr;
      if (ctx.file)
	{
	  FileScope &fs = file_scope (ctx.file);
	  auto it = fs.aliases.find (mod_alias);
	  if (it != fs.aliases.end ())
	    m = it->second;
	}
      if (!m && ctx.mod && (mod_alias == ctx.mod->name
			    || mod_alias == ctx.mod->path))
	m = ctx.mod;
      if (!m)
	{
	  if (!quiet)
	    error_at (loc, "unknown module %qs", mod_alias.c_str ());
	  return quiet ? nullptr : bt.err;
	}
      auto it = m->types.find (name);
      if (it == m->types.end ())
	{
	  if (!quiet)
	    error_at (loc, "unknown type %<%s.%s%>", mod_alias.c_str (),
		      name.c_str ());
	  return quiet ? nullptr : bt.err;
	}
      return it->second;
    }
  if (ctx.subst)
    {
      auto it = ctx.subst->find (name);
      if (it != ctx.subst->end ())
	return it->second;
    }
  if (ctx.locals)
    {
      auto it = ctx.locals->find (name);
      if (it != ctx.locals->end ())
	return it->second;
    }
  if (VType *p = primitive_type (name))
    {
      /* As with the official V compiler, isize and usize are deprecated,
	 for int and uint.  */
      if ((name == "isize" || name == "usize") && loc != UNKNOWN_LOCATION
	  && !(ctx.mod && ctx.mod->is_vlib))
	{
	  static std::set<location_t> warned;
	  if (warned.insert (loc).second)
	    warning_at (loc, OPT_Wdeprecated_declarations,
			"%qs is deprecated; use %qs instead", name.c_str (),
			name == "isize" ? "int" : "uint");
	}
      return p;
    }
  if (ctx.mod)
    {
      auto it = ctx.mod->types.find (name);
      if (it != ctx.mod->types.end ())
	return it->second;
    }
  if (ctx.file)
    {
      FileScope &fs = file_scope (ctx.file);
      auto it = fs.symbols.find (name);
      if (it != fs.symbols.end ())
	{
	  auto jt = it->second.first->types.find (name);
	  if (jt != it->second.first->types.end ())
	    return jt->second;
	}
    }
  if (comp.builtin)
    {
      auto it = comp.builtin->types.find (name);
      if (it != comp.builtin->types.end ())
	return it->second;
    }
  if (name == "thread")
    return thread_of (bt.void_);
  if (name == "array")
    {
      if (bt.array_struct)
	return bt.array_struct;
      /* The untyped array of the official compiler's builtin module, which
	 any array converts to: an array of void here.  As in the official
	 compiler, only a few library modules may use it.  */
      const std::string &m = ctx.mod ? ctx.mod->path : std::string ();
      if (m != "builtin" && m != "os" && m != "strconv" && m != "sync"
	  && !quiet)
	error_at (loc, "%<array%> is an internal type, it cannot be used "
		       "directly.  Use %<[]int%>, %<[]Foo%> etc");
      return array_of (bt.void_);
    }
  if (undeclared_params_ok && !quiet && name.size () == 1
      && ISUPPER (name[0]))
    return bt.int_;
  if (!quiet)
    error_at (loc, "unknown type %qs", name.c_str ());
  return quiet ? nullptr : bt.err;
}

bool anon_type_params_ok;

/* Add to OUT the names that T and its parts name without a module.  */

static void
typeref_names (TypeRef *t, std::set<std::string> &out)
{
  if (!t)
    return;
  if (t->kind == TR_NAME && t->mod.empty ())
    out.insert (t->name);
  for (auto *a : t->args)
    typeref_names (a, out);
  typeref_names (t->elem, out);
  typeref_names (t->elem2, out);
  if (t->sig)
    {
      for (auto &p : t->sig->params)
	typeref_names (p.type, out);
      typeref_names (t->sig->ret, out);
    }
  if (t->anon)
    for (auto &f : t->anon->fields)
      typeref_names (f.type, out);
}

VType *
resolve_type (TypeRef *t, const TypeCtx &ctx)
{
  if (!t)
    return bt.void_;
  switch (t->kind)
    {
    case TR_NAME:
      {
	VType *base = lookup_type_name (t->mod, t->name, ctx, t->loc);
	if (is_error (base))
	  return base;
	if (!t->args.empty ())
	  {
	    std::vector<VType *> args;
	    for (auto *a : t->args)
	      args.push_back (resolve_type (a, ctx));
	    if (!base->is_generic_template)
	      {
		error_at (t->loc, "type %qs is not generic",
			  base->name.c_str ());
		return base;
	      }
	    return instantiate_struct (base, args, t->loc);
	  }
	return base;
      }
    case TR_PTR:
      {
	VType *e = resolve_type (t->elem, ctx);
	if (is_error (e))
	  return e;
	return ptr_to (e);
      }
    case TR_COMPTIME:
      return comptime_fn_type (t, ctx);
    case TR_TYPE:
      error_at (t->loc, "%<type%> is only the result of functions that run "
		"while compiling");
      return bt.err;
    case TR_TYPEOF:
      {
	if (!ctx.fc)
	  {
	    error_at (t->loc, "%<typeof%> names a type only in functions");
	    return bt.err;
	  }
	VType *e = typeof_type (*ctx.fc, t->size, t->loc);
	return e ? e : bt.err;
      }
    case TR_ARRAY:
      {
	VType *e = resolve_type (t->elem, ctx);
	if (is_error (e))
	  return e;
	return array_of (e);
      }
    case TR_VARIADIC:
      {
	VType *e = resolve_type (t->elem, ctx);
	if (is_error (e))
	  return e;
	return array_of (e);
      }
    case TR_FIXED:
      {
	VType *e = resolve_type (t->elem, ctx);
	if (is_error (e))
	  return e;
	bool ok = true;
	long long n = const_int_value (t->size, ctx, &ok);
	if (!ok)
	  {
	    error_at (t->loc, "fixed array size must be a compile-time "
			      "integer constant");
	    n = 1;
	  }
	else if (n <= 0)
	  {
	    /* The official compiler's wording, field name included.  */
	    error_at (t->loc, "fixed size cannot be zero or negative "
			      "(%s: %lld)", "fixed_size", n);
	    n = 1;
	  }
	return fixed_of (e, n);
      }
    case TR_MAP:
      {
	VType *k = resolve_type (t->elem, ctx);
	VType *v = resolve_type (t->elem2, ctx);
	if (is_error (k) || is_error (v))
	  return bt.err;
	/* As V's documentation has it, also where the key is what a type
	   parameter stands for.  */
	if (k->kind == TK_ALIAS)
	  resolve_alias (k);
	if (unalias (k)->kind == TK_STRUCT && !unalias (k)->is_c)
	  {
	    static std::set<std::pair<location_t, VType *> > reported;
	    if (reported.insert (std::make_pair (t->loc, k)).second)
	      error_at (t->loc, "map key type %qs not supported",
			k->name.c_str ());
	  }
	return map_of (k, v);
      }
    case TR_OPTION:
      {
	VType *e = t->elem ? resolve_type (t->elem, ctx) : bt.void_;
	/* `?T` of a type parameter T that is an option is that option, as
	   with the official compiler: there are no options of options.  */
	if (e && e->kind == TK_OPTION)
	  return e;
	return option_of (e);
      }
    case TR_RESULT:
      return result_of (t->elem ? resolve_type (t->elem, ctx) : bt.void_);
    case TR_CHAN:
      return chan_of (resolve_type (t->elem, ctx));
    case TR_THREAD:
      return thread_of (t->elem ? resolve_type (t->elem, ctx) : bt.void_);
    case TR_SHARED:
      return shared_of (resolve_type (t->elem, ctx));
    case TR_ATOMIC:
      return resolve_type (t->elem, ctx);
    case TR_TUPLE:
      {
	std::vector<VType *> e;
	for (auto *a : t->args)
	  e.push_back (resolve_type (a, ctx));
	return tuple_of (e);
      }
    case TR_FN:
      {
	std::vector<VType *> ps;
	std::vector<bool> muts;
	bool variadic = false;
	for (auto &p : t->sig->params)
	  {
	    if (p.is_variadic && t->sig->c_variadic)
	      break;
	    VType *pt = resolve_type (p.type, ctx);
	    if (p.is_variadic)
	      {
		variadic = true;
		pt = array_of (pt);
	      }
	    if (p.is_shared && refuse_shared_reference (pt, p.loc))
	      pt = bt.err;
	    ps.push_back (p.is_shared && !is_error (pt) ? shared_of (pt) : pt);
	    muts.push_back (p.is_mut);
	  }
	VType *ret = t->sig->ret ? resolve_type (t->sig->ret, ctx) : bt.void_;
	return fn_type (ps, muts, ret, variadic, t->sig->c_variadic);
      }
    case TR_ANON_STRUCT:
    case TR_ANON_UNION:
      {
	if (!t->anon)
	  return bt.err;
	/* Cache on the decl so that the same anonymous struct type is
	   used each time, for each of the types that the type parameters
	   in it stand for.  */
	std::string targs, tkey;
	if (ctx.subst && !ctx.subst->empty ())
	  {
	    std::set<std::string> names;
	    typeref_names (t, names);
	    for (auto &s : *ctx.subst)
	      if (s.second && names.count (s.first))
		{
		  targs += "_" + s.second->cname;
		  tkey += type_identity (s.second) + ",";
		}
	    /* As with the official compiler, that of a field of a generic
	       struct does not know the type parameters of the struct.  */
	    if (!targs.empty () && !anon_type_params_ok)
	      {
		static std::set<StructDecl *> reported;
		if (reported.insert (t->anon).second)
		  error_at (t->loc, "an anonymous %qs cannot use type "
				    "parameters; declare a generic one with a "
				    "name", t->kind == TR_ANON_UNION ? "union"
					    : "struct");
		return bt.err;
	      }
	  }
	static std::map<std::pair<StructDecl *, std::string>, VType *>
	  anon_cache;
	auto it = anon_cache.find (std::make_pair (t->anon, tkey));
	if (it != anon_cache.end ())
	  return it->second;
	VType *st = new VType ();
	st->kind = TK_STRUCT;
	/* Named after where it is declared, which is the same in each module
	   that uses it, as the linker merges what is generated for types by
	   their names.  */
	expanded_location x = expand_location (t->anon->loc != UNKNOWN_LOCATION
					       ? t->anon->loc : t->loc);
	std::string file = x.file ? lbasename (x.file) : "";
	for (char &c : file)
	  if (!ISALNUM (c))
	    c = '_';
	std::string buf = "_VAnonStruct_" + file + "_" + std::to_string (x.line)
			  + "_" + std::to_string (x.column);
	st->name = t->kind == TR_ANON_UNION ? "union" : "struct";
	st->cname = std::string (ctx.mod ? ctx.mod->cprefix + "__" : "")
		    + buf + targs;
	st->ident = buf + "[" + tkey + "]";
	st->decl = t->anon;
	t->anon->name = buf;
	t->anon->mod = ctx.mod;
	if (!t->anon->file)
	  t->anon->file = ctx.file;
	st->mod = ctx.mod;
	st->st = new StructInfo ();
	st->st->is_union = t->kind == TR_ANON_UNION;
	if (ctx.subst)
	  st->st->subst = *ctx.subst;
	anon_cache[std::make_pair (t->anon, tkey)] = st;
	return st;
      }
    }
  return bt.err;
}

VType *
instantiate_struct (VType *tmpl, const std::vector<VType *> &args,
		    location_t loc)
{
  if (args.size () != tmpl->generic_params.size ())
    {
      error_at (loc, "type %qs expects %u type arguments, got %u",
		tmpl->name.c_str (), (unsigned) tmpl->generic_params.size (),
		(unsigned) args.size ());
      return bt.err;
    }
  static std::map<std::string, VType *> cache;
  char kb[32];
  snprintf (kb, sizeof kb, "%p", (void *) tmpl);
  std::string key = kb;
  for (auto *a : args)
    {
      snprintf (kb, sizeof kb, ",%p", (void *) a);
      key += kb;
    }
  auto it = cache.find (key);
  if (it != cache.end ())
    return it->second;
  VType *t = new VType ();
  t->kind = tmpl->kind;
  t->decl = tmpl->decl;
  t->mod = tmpl->mod;
  t->generic_of = tmpl;
  t->elems = args;
  t->is_c = tmpl->is_c;
  std::string an, ac;
  for (size_t i = 0; i < args.size (); i++)
    {
      an += (i ? ", " : "") + args[i]->name;
      ac += "_" + args[i]->cname;
    }
  t->name = tmpl->name + "[" + an + "]";
  t->cname = tmpl->cname + "_T" + ac;
  std::map<std::string, VType *> subst;
  for (size_t i = 0; i < args.size (); i++)
    subst[tmpl->generic_params[i]] = args[i];
  if (tmpl->kind == TK_STRUCT)
    {
      t->st = new StructInfo ();
      t->st->is_union = tmpl->st->is_union;
      t->st->subst = subst;
    }
  else if (tmpl->kind == TK_IFACE)
    t->iface = new IfaceInfo ();
  cache[key] = t;
  bool any_generic = false;
  for (auto *a : args)
    any_generic |= type_has_generic (a);
  if (tmpl->kind == TK_SUM || tmpl->kind == TK_ALIAS)
    {
      TypeDecl *td = static_cast<TypeDecl *> (tmpl->decl);
      TypeCtx ctx;
      ctx.mod = tmpl->mod;
      ctx.file = td->file;
      ctx.subst = &subst;
      if (tmpl->kind == TK_ALIAS)
	t->elem = resolve_type (td->variants[0], ctx);
      else
	{
	  for (size_t i = 0; i < td->variants.size (); i++)
	    t->elems.push_back (td->variants[i]
				? resolve_type (td->variants[i], ctx)
				: bt.void_);
	  /* elems holds args first; move variants into place.  */
	  std::vector<VType *> variants (t->elems.begin () + args.size (),
					 t->elems.end ());
	  t->elems.resize (args.size ());
	  t->params = variants;	/* Variant types of a generic sum.  */
	  t->variant_names = td->variant_names;
	}
    }
  (void) any_generic;
  return t;
}

/* Variants of a sum type (generic instances keep them in params).  */

const std::vector<VType *> &
sum_variants (VType *t)
{
  if (t->generic_of)
    return t->params;
  if (t->elems.empty () && t->decl)
    {
      TypeDecl *td = static_cast<TypeDecl *> (t->decl);
      TypeCtx ctx;
      ctx.mod = t->mod;
      ctx.file = td->file;
      for (size_t i = 0; i < td->variants.size (); i++)
	t->elems.push_back (td->variants[i] ? resolve_type (td->variants[i],
							    ctx)
					    : bt.void_);
      t->variant_names = td->variant_names;
    }
  return t->elems;
}

/* The names of the named variants of the sum type T, which its variants
   come with.  */

/* The name of the named variant NAME of the sum type T, as the official
   V compiler prints it: Expr.Count, without the module of T.  */

std::string
variant_type_name (VType *t, const std::string &name)
{
  std::string n = t->name;
  if (t->mod && t->mod->path != "main")
    {
      std::string prefix = type_qualifier (t->mod) + ".";
      if (n.compare (0, prefix.size (), prefix) == 0)
	n = n.substr (prefix.size ());
    }
  return n + "." + name;
}

const std::vector<std::string> &
sum_variant_names (VType *t)
{
  if (t->kind == TK_SUM)
    sum_variants (t);
  return t->variant_names;
}

void
resolve_alias (VType *t)
{
  if (t->kind != TK_ALIAS || t->elem || t->generic_of || !t->decl)
    return;
  TypeDecl *td = static_cast<TypeDecl *> (t->decl);
  TypeCtx ctx;
  ctx.mod = t->mod;
  ctx.file = td->file;
  std::map<std::string, VType *> subst;
  for (auto &g : t->generic_params)
    subst[g] = generic_param_type (g);
  if (!subst.empty ())
    ctx.subst = &subst;
  t->elem = bt.err;
  bool saved = undeclared_params_ok;
  undeclared_params_ok = flag_v_issue_compatible;
  t->elem = resolve_type (td->variants[0], ctx);
  undeclared_params_ok = saved;
  /* The official compiler takes an alias of a shared type for one of a
     reference, which nothing locks.  */
  if (flag_v_issue_compatible && t->elem && t->elem->kind == TK_SHARED)
    t->elem = ptr_to (t->elem->elem);
}

void
resolve_struct (VType *t)
{
  if (t->kind != TK_STRUCT || !t->st || t->st->resolved || t->st->resolving)
    return;
  t->st->resolving = true;
  StructDecl *sd = static_cast<StructDecl *> (t->decl);
  if (!sd)
    {
      t->st->resolved = true;
      t->st->resolving = false;
      return;
    }
  TypeCtx ctx;
  ctx.mod = t->mod ? t->mod : sd->mod;
  ctx.file = sd->file;
  std::map<std::string, VType *> subst = t->st->subst;
  if (!t->st->locals.empty ())
    ctx.locals = &t->st->locals;
  if (t->is_generic_template)
    for (auto &g : t->generic_params)
      subst[g] = generic_param_type (g);
  if (!subst.empty ())
    ctx.subst = &subst;
  t->st->is_params = find_attr (sd->attrs, "params") != nullptr;
  t->st->is_heap = find_attr (sd->attrs, "heap") != nullptr;
  t->st->is_noinit = find_attr (sd->attrs, "noinit") != nullptr;
  t->st->is_packed = find_attr (sd->attrs, "packed") != nullptr;
  for (auto &fd : sd->fields)
    {
      FieldInfo fi;
      fi.name = fd.name;
      fi.type = resolve_type (fd.type, ctx);
      if (t->is_c || t->in_c_struct)
	{
	  TypeRef *r = fd.type;
	  VType *x = fi.type;
	  for (; r && x; r = r->elem, x = x->elem)
	    if (r->kind == TR_ANON_STRUCT || r->kind == TR_ANON_UNION)
	      {
		if (x->kind == TK_STRUCT)
		  x->in_c_struct = true;
		break;
	      }
	}
      if ((!t->is_c && unknown_c_layout (fi.type, fd.loc))
	  || refuse_bare_iface (fi.type, fd.loc))
	fi.type = bt.err;
      fi.def = fd.def;
      fi.is_pub = fd.is_pub;
      /* Those of C are as mutable as the value, as with the official
	 compiler.  */
      fi.is_mut = fd.is_mut || t->is_c;
      /* The fields of an anonymous struct or union are public and
	 mutable, as with the official compiler, as those of the anonymous
	 struct that a literal makes are.  */
      if (sd->name.compare (0, 12, "_VAnonStruct") == 0)
	fi.is_pub = fi.is_mut = true;
      fi.is_global = fd.is_global;
      fi.is_embed = fd.is_embed;
      fi.is_volatile = fd.is_volatile;
      fi.is_c_ptr = fd.type && fd.type->kind == TR_NAME
		    && fd.type->mod.empty ()
		    && (fd.type->name == "charptr"
			|| fd.type->name == "byteptr");
      /* `name atomic T`.  */
      if (fd.type && fd.type->kind == TR_ATOMIC && fi.type
	  && !is_error (fi.type))
	{
	  if (atomic_type_ok (fi.type))
	    fi.is_atomic = true;
	  else
	    stricter_rule (fd.loc, Upstream::none,
			   "an atomic value is a number, a %<bool%>, an "
			   "%<enum%>, a pointer or a function of at most 8 "
			   "bytes");
	}
      fi.attrs = &fd.attrs;
      fi.loc = fd.loc;
      if (fd.is_embed && fi.type && fi.type->decl)
	fi.name = fi.type->decl->name;
      if (fi.type && fi.type->kind == TK_ALIAS)
	resolve_alias (fi.type);
      /* As the official V compiler has it, a mutable field does not share
	 a constant map.  */
      if (fi.is_mut && fi.def && fi.def->kind == E_IDENT && fi.type
	  && unalias (fi.type)->kind == TK_MAP && ctx.mod
	  && find_const (ctx.mod, fi.def->name))
	error_at (fi.def->loc, "cannot copy map: call %<clone%> method (or use "
		  "a reference)");
      t->st->fields.push_back (fi);
    }
  t->st->resolved = true;
  t->st->resolving = false;
}

/* The enum whose values resolve_enum computes, whose earlier values
   `.name` names in the later ones.  */
static VType *enum_resolving;

void
resolve_enum (VType *t)
{
  if (t->kind != TK_ENUM || t->en->resolved)
    return;
  t->en->resolved = true;
  VType *saved_resolving = enum_resolving;
  enum_resolving = t;
  EnumDecl *ed = static_cast<EnumDecl *> (t->decl);
  TypeCtx ctx;
  ctx.mod = t->mod;
  ctx.file = ed->file;
  t->en->base = ed->base ? resolve_type (ed->base, ctx) : bt.int_;
  long long next = 0;
  bool unknown = false;
  for (size_t i = 0; i < ed->fields.size (); i++)
    {
      auto &f = ed->fields[i];
      long long v = next;
      /* As with the official compiler, a value of an enum, `Enum.name`,
	 is no integer there, unlike `.name` and `int(Enum.name)`.  */
      std::function<Expr *(Expr *)> enum_operand = [&] (Expr *x) -> Expr * {
	if (!x)
	  return nullptr;
	if (x->kind == E_PAREN)
	  return enum_operand (x->a);
	if (x->kind == E_PREFIX)
	  return enum_operand (x->a);
	if (x->kind == E_INFIX)
	  {
	    Expr *l = enum_operand (x->a);
	    return l ? l : enum_operand (x->b);
	  }
	if (x->kind == E_SELECTOR && x->a && x->a->kind == E_IDENT)
	  {
	    VType *et = lookup_type_name ("", x->a->name, ctx, x->loc, true);
	    if (et && et->kind == TK_ENUM)
	      return x;
	  }
	if (x->kind == E_SELECTOR && x->a && x->a->kind == E_SELECTOR
	    && x->a->a && x->a->a->kind == E_IDENT)
	  {
	    VType *et = lookup_type_name (x->a->a->name, x->a->name, ctx,
					  x->loc, true);
	    if (et && unalias (et)->kind == TK_ENUM)
	      return x;
	  }
	return nullptr;
      };
      if (f.value)
	if (Expr *x = enum_operand (f.value))
	  {
	    error_at (x->loc, "the value of a field of an enum must be an "
		      "integer, not a value of %qs; use %<.%s%> or "
		      "%<int(%s)%>", expr_to_string (x->a).c_str (),
		      x->name.c_str (),
		      expr_to_string (x).c_str ());
	    f.value = nullptr;
	  }
      if (f.value)
	{
	  bool ok = true;
	  v = const_int_value (f.value, ctx, &ok);
	  /* A value that compile-time evaluation gives, or that needs one,
	     may be among those that it evaluates later: it is an error only
	     where what runs uses it.  */
	  unknown = !ok && ctfe_child_mode ();
	  if (!ok && !unknown)
	    error_at (f.loc, "enum value must be a compile-time constant");
	}
      if (t->en->is_flag)
	{
	  long long bit = f.value ? v : (long long) i;
	  t->en->values.push_back (1LL << bit);
	  next = bit + 1;
	}
      else
	{
	  t->en->values.push_back (v);
	  next = v + 1;
	}
      t->en->unknown.push_back (unknown);
      t->en->names.push_back (f.name);
      t->en->escaped.push_back (f.escaped);
      t->en->attrs.push_back (&f.attrs);
    }
  enum_resolving = saved_resolving;
}

std::string
plain_name (const std::string &name)
{
  return !name.empty () && name[0] == '@' ? name.substr (1) : name;
}

std::string
symbol_part (const std::string &name)
{
  return !name.empty () && name[0] == '@' ? "_v_" + name.substr (1) : name;
}

int
enum_value_index (VType *t, const std::string &name)
{
  std::string plain = plain_name (name);
  bool escaped = plain.size () != name.size ();
  /* As with the official compiler, the `@` escapes keywords only.  */
  bool keyword = keyword_name_p (plain);
  if (escaped && !keyword)
    return -1;
  int other = -1;
  for (size_t i = 0; i < t->en->names.size (); i++)
    if (t->en->names[i] == plain)
      {
	if (t->en->escaped[i] == escaped)
	  return (int) i;
	if (other < 0 && keyword)
	  other = (int) i;
      }
  return other;
}

static void
add_iface_members (VType *t, InterfaceDecl *id, TypeCtx &ctx)
{
  for (auto *e : id->embeds)
    {
      VType *et = resolve_type (e, ctx);
      if (et->kind != TK_IFACE)
	{
	  error_at (e->loc, "%qs is not an interface", et->name.c_str ());
	  continue;
	}
      /* A generic interface embedded without type arguments in a generic
	 interface takes those of the one that embeds it, as with the
	 official V compiler: IFoo in `interface IBar[T] { IFoo }` is
	 IFoo[T].  */
      if (et->is_generic_template && ctx.subst
	  && et->generic_params.size () <= t->elems.size ())
	{
	  std::vector<VType *> args;
	  for (auto &gp : et->generic_params)
	    {
	      auto it = ctx.subst->find (gp);
	      args.push_back (it != ctx.subst->end () ? it->second
			      : generic_param_type (gp));
	    }
	  et = instantiate_struct (et, args, e->loc);
	}
      resolve_iface (et);
      t->iface->embeds.push_back (et);
      for (auto &f : et->iface->fields)
	t->iface->fields.push_back (f);
      for (auto &m : et->iface->methods)
	t->iface->methods.push_back (m);
    }
  for (auto &fd : id->fields)
    {
      FieldInfo fi;
      fi.name = fd.name;
      fi.type = resolve_type (fd.type, ctx);
      fi.is_mut = fd.is_mut;
      fi.is_global = fd.is_global;
      fi.is_pub = true;
      fi.loc = fd.loc;
      t->iface->fields.push_back (fi);
    }
  for (auto *md : id->methods)
    {
      IfaceMethod im;
      im.name = md->name;
      im.is_mut = md->iface_mut;
      im.is_unsafe = find_attr (md->attrs, "unsafe") != nullptr;
      TypeCtx mctx = ctx;
      for (auto &p : md->sig.params)
	{
	  VType *pt = resolve_type (p.type, mctx);
	  /* The official compiler does not know the syntax here.  */
	  if (p.is_shared)
	    error_at (p.loc, "a method of an interface cannot take a "
		      "%<shared%> argument");
	  if (p.is_variadic)
	    {
	      im.variadic = true;
	      pt = array_of (pt);
	    }
	  im.params.push_back (pt);
	  im.param_mut.push_back (p.is_mut);
	}
      im.ret = md->sig.ret ? resolve_type (md->sig.ret, mctx) : bt.void_;
      bool dup = false;
      for (auto &x : t->iface->methods)
	if (x.name == im.name)
	  dup = true;
      if (!dup)
	t->iface->methods.push_back (im);
    }
}

void
resolve_iface (VType *t)
{
  if (t->kind != TK_IFACE || t->iface->resolved || t->iface->resolving)
    return;
  t->iface->resolving = true;
  InterfaceDecl *id = static_cast<InterfaceDecl *> (t->decl);
  TypeCtx ctx;
  ctx.mod = t->mod;
  ctx.file = id->file;
  std::map<std::string, VType *> subst;
  if (t->generic_of)
    for (size_t i = 0; i < t->elems.size (); i++)
      subst[t->generic_of->generic_params[i]] = t->elems[i];
  else
    for (auto &g : t->generic_params)
      subst[g] = generic_param_type (g);
  if (!subst.empty ())
    ctx.subst = &subst;
  add_iface_members (t, id, ctx);
  t->iface->resolved = true;
  t->iface->resolving = false;
}

/* Report a shared parameter at LOC whose type T is a reference, which as V's
   documentation has it is unsupported: the parameter refers to the shared
   value already.  */

bool
refuse_shared_reference (VType *t, location_t loc)
{
  if (!t || unalias (t)->kind != TK_PTR)
    return false;
  error_at (loc, "a %<shared%> parameter cannot be a reference, as it refers "
		 "to the shared value already; remove %<&%> from its type");
  return true;
}

void
resolve_fn (FnInfo *f)
{
  if (f->resolved || f->resolving)
    return;
  f->resolving = true;
  FnDecl *fd = f->decl;
  TypeCtx ctx;
  ctx.mod = f->mod;
  ctx.file = fd->file;
  std::map<std::string, VType *> subst = f->subst;
  if (f->is_generic && !f->generic_of)
    for (auto &g : f->generic_params)
      if (!subst.count (g))
	subst[g] = generic_param_type (g);
  /* Methods of generic instances get the instance's arguments.  */
  if (!subst.empty ())
    ctx.subst = &subst;
  if (fd->is_method)
    {
      VType *rt = resolve_type (fd->receiver.type, ctx);
      if (fd->receiver.is_shared)
	refuse_shared_reference (rt, fd->receiver.loc);
      f->recv_ptr = rt->kind == TK_PTR || fd->receiver.is_mut;
      f->recv_mut = fd->receiver.is_mut;
      f->recv_shared = fd->receiver.is_shared;
      if (rt->kind == TK_PTR)
	rt = rt->elem;
      f->recv = rt;
      /* The methods of concrete receivers of generic types, as the
	 instances of the other methods of their names, have the receiver's
	 type arguments in their symbols: Expect_Array_int__name.  */
      if (f->structured_recv && f->n_recv_generics == 0 && !f->generic_of
	  && rt->generic_of && !rt->elems.empty ()
	  && f->symbol == f->v_symbol)
	{
	  for (auto *a : rt->elems)
	    f->sym_recv_args += (f->sym_recv_args.empty () ? "" : "__")
				+ symbol_type_name (a);
	  f->v_symbol = f->sym_base + "_" + f->sym_recv_args + f->sym_sep
			+ f->sym_method;
	  if (!plain_type_p (rt) || !plain_name_p (f->sym_method)
	      || declared_symbol_p (f->mod, f->v_symbol))
	    f->v_symbol += symbol_hash (type_identity (rt) + "." + fd->name);
	  f->symbol = f->v_symbol;
	}
    }
  for (auto &p : fd->sig.params)
    {
      if (p.is_variadic && fd->sig.c_variadic && fd->is_c)
	break;
      VType *pt = resolve_type (p.type, ctx);
      if (refuse_bare_iface (pt, p.loc))
	pt = bt.err;
      if (p.is_shared && refuse_shared_reference (pt, p.loc))
	pt = bt.err;
      /* As with the official V compiler, mut parameters are references
	 to values that a function changes in place.  A `mut value T` or a
	 `mut value ?T` of a generic T takes any type, int and string
	 included.  */
      TypeRef *gt = p.type && p.type->kind == TR_OPTION ? p.type->elem
							  : p.type;
      bool generic_param = gt && gt->kind == TR_NAME && gt->mod.empty ()
			   && gt->args.empty () && subst.count (gt->name);
      if (p.is_mut && !fd->is_c && pt && pt->kind != TK_ALIAS
	  && !generic_param)
	{
	  VType *u = unalias (pt);
	  /* An option of what may be mutable is too: the callee changes
	     the caller's option.  As for a parameter of an alias, an
	     option of an alias passes whatever the alias names.  */
	  bool alias_payload = false;
	  if (u->kind == TK_OPTION && u->elem)
	    {
	      alias_payload = u->elem->kind == TK_ALIAS;
	      u = unalias (u->elem);
	    }
	  if (!alias_payload
	      && u->kind != TK_PTR && u->kind != TK_VOIDPTR
	      && u->kind != TK_ARRAY && u->kind != TK_FIXED
	      && u->kind != TK_MAP && u->kind != TK_STRUCT
	      && u->kind != TK_SUM && u->kind != TK_IFACE
	      && u->kind != TK_ENUM && u->kind != TK_GENERIC
	      && u->kind != TK_ERROR)
	    error_at (p.loc, "mutable arguments are only allowed for arrays, "
		      "interfaces, maps, pointers, structs or their aliases");
	}
      if (p.is_variadic)
	{
	  f->variadic = true;
	  pt = array_of (pt);
	}
      f->params.push_back (pt);
      f->param_mut.push_back (p.is_mut || p.is_shared);
      f->param_names.push_back (p.name);
    }
  f->c_variadic = fd->sig.c_variadic;
  f->ret = fd->sig.ret ? resolve_type (fd->sig.ret, ctx) : bt.void_;
  f->noreturn = find_attr (fd->attrs, "noreturn") != nullptr;
  f->resolved = true;
  f->resolving = false;
}

FnInfo *
instantiate_fn (FnInfo *g, const std::vector<VType *> &targs,
		location_t loc)
{
  if (targs.size () != g->generic_params.size ())
    {
      error_at (loc, "function %qs expects %u type arguments, got %u",
		g->name.c_str (), (unsigned) g->generic_params.size (),
		(unsigned) targs.size ());
      return nullptr;
    }
  /* Types are unique, unlike their names.  */
  std::string key;
  for (auto *a : targs)
    {
      char kb[32];
      snprintf (kb, sizeof kb, "%p,", (void *) a);
      key += kb;
    }
  auto it = g->instances.find (key);
  if (it != g->instances.end ())
    return it->second;
  FnInfo *f = new FnInfo ();
  f->decl = g->decl;
  f->mod = g->mod;
  f->name = g->name;
  f->is_c = g->is_c;
  f->generic_of = g;
  f->generic_params = g->generic_params;
  f->subst = g->subst;
  for (size_t i = 0; i < targs.size (); i++)
    f->subst[g->generic_params[i]] = targs[i];
  /* The symbols of the official compiler: Type_R1__R2__method for the
     methods of generic types, Type_M__R__method where a method has type
     parameters of its own, and fn_T_A1_A2 for functions.  */
  std::string margs;
  if (!g->sym_base.empty () && !g->is_static_method)
    {
      size_t nr = std::min (g->n_recv_generics, targs.size ());
      std::string rargs = g->sym_recv_args;
      for (size_t i = 0; i < targs.size (); i++)
	{
	  std::string &s = i < nr ? rargs : margs;
	  if (!s.empty ())
	    s += "__";
	  s += symbol_type_name (targs[i]);
	}
      /* An instance of a method of a structured receiver pattern has the
	 receiver's type arguments, not those of the pattern, which other
	 receivers' methods of the name may have too.  */
      if (g->structured_recv && nr > 0 && g->decl && g->decl->is_method)
	{
	  TypeCtx ctx;
	  ctx.mod = g->mod;
	  ctx.file = g->decl->file;
	  ctx.subst = &f->subst;
	  VType *rt = resolve_type (g->decl->receiver.type, ctx);
	  while (rt && rt->kind == TK_PTR)
	    rt = rt->elem;
	  if (rt && !is_error (rt) && rt->generic_of && !rt->elems.empty ())
	    {
	      rargs.clear ();
	      for (auto *a : rt->elems)
		rargs += (rargs.empty () ? "" : "__") + symbol_type_name (a);
	    }
	}
      std::string mid = margs;
      if (!rargs.empty ())
	mid += (mid.empty () ? "" : "__") + rargs;
      f->symbol = g->sym_base + "_" + mid + g->sym_sep + g->sym_method;
    }
  else
    {
      f->symbol = g->symbol + "_T";
      for (auto *a : targs)
	f->symbol += "_" + type_arg_symbol_name (symbol_type_name (a));
    }
  /* Where another instance could have that name too, or where a function that
     the module declares has it, it ends with a hash of what it is.  */
  {
    const FnDecl *d = g->decl;
    std::string text = g->mod ? g->mod->path + "." : std::string (".");
    bool plain = plain_module_p (g->mod)
		 && (d->is_operator || plain_name_p (d->name));
    if (d->is_method)
      {
	TypeCtx ctx;
	ctx.mod = g->mod;
	ctx.file = d->file;
	ctx.subst = &f->subst;
	VType *rt = resolve_type (d->receiver.type, ctx);
	while (rt && rt->kind == TK_PTR)
	  rt = rt->elem;
	plain = plain && rt && plain_type_p (rt);
	text += "(" + type_identity (rt) + ").";
      }
    else if (!d->static_type.empty ())
      {
	plain = plain && d->static_type.find ('_') == std::string::npos;
	text += d->static_type + "::";
      }
    text += d->name + "[";
    for (auto &p : f->subst)
      {
	plain = plain && p.second && plain_type_p (p.second);
	text += p.first + "=" + type_identity (p.second) + ",";
      }
    if (!plain || declared_symbol_p (g->mod, f->symbol))
      f->symbol += symbol_hash (text);
  }
  f->is_static_method = g->is_static_method;
  bool concrete = true;
  for (auto *a : targs)
    if (type_has_generic (a))
      concrete = false;
  f->emit_body = concrete && g->decl->body != nullptr;
  f->is_comdat = true;
  g->instances[key] = f;
  resolve_fn (f);
  if (f->emit_body)
    comp.pending_bodies.push_back (f);
  return f;
}

/* How well the receiver of method C fits the instance T of a generic
   type: 3 for a concrete receiver that is T, 2 for a structured pattern
   that T matches, 1 for a plain generic receiver, 0 for none.  */

static int
receiver_match (FnInfo *c, VType *t)
{
  if (!c->structured_recv)
    return 1;
  TypeCtx ctx;
  ctx.mod = c->mod;
  ctx.file = c->decl->file;
  std::map<std::string, VType *> s;
  for (size_t i = 0; i < c->n_recv_generics && i < c->generic_params.size ();
       i++)
    s[c->generic_params[i]] = generic_param_type (c->generic_params[i]);
  ctx.subst = &s;
  VType *p = resolve_type (c->decl->receiver.type, ctx);
  while (p && p->kind == TK_PTR)
    p = p->elem;
  if (!p || is_error (p))
    return 0;
  if (c->n_recv_generics == 0)
    return unalias (p) == unalias (t) ? 3 : 0;
  std::map<std::string, VType *> out;
  unify (p, t, out);
  VType *r = substitute (p, out);
  if (!r || unalias (r) != unalias (t))
    return 0;
  return 2;
}

/* Of the methods of the name of F that modules declare for the same C
   struct, the one for a receiver that is a reference, if REF, or a value;
   F if none is.  */

FnInfo *
c_receiver_method (FnInfo *f, bool ref)
{
  if (!f || !f->recv || !f->recv->is_c)
    return f;
  auto fits = [&] (FnInfo *g) {
    TypeRef *r = g->decl ? g->decl->receiver.type : nullptr;
    return !g->decl || (r && r->kind == TR_PTR) == ref;
  };
  if (!fits (f))
    for (auto *a : f->recv_alts)
      if (fits (a))
	return a;
  return f;
}

/* Find method NAME of type T, looking through aliases, embedded structs
   and generic templates.  */

static FnInfo *
method_on (VType *t, const std::string &name)
{
  auto it = t->methods.find (name);
  if (it != t->methods.end ())
    return it->second;
  if (t->generic_of)
    {
      auto jt = t->generic_of->methods.find (name);
      if (jt != t->generic_of->methods.end ())
	{
	  FnInfo *g = jt->second;
	  /* Of the methods of this name for several receiver patterns,
	     that of the concrete receiver T is first, then that of a
	     structured pattern that T matches, then the plain one.  */
	  if (!g->recv_alts.empty () || g->structured_recv)
	    {
	      FnInfo *best = nullptr;
	      int best_rank = 0;
	      int r = receiver_match (g, t);
	      if (r > best_rank)
		best = g, best_rank = r;
	      for (auto *a : g->recv_alts)
		if ((r = receiver_match (a, t)) > best_rank)
		  best = a, best_rank = r;
	      if (!best)
		return nullptr;
	      g = best;
	    }
	  /* A structured receiver pattern (Expect[[]T]) binds its own
	     parameters, at the call.  */
	  if (g->structured_recv)
	    return g;
	  /* Instantiate with the receiver's arguments; any extra generic
	     parameters of the method stay generic and are inferred at the
	     call.  */
	  std::vector<VType *> args;
	  std::vector<std::string> &tps = t->generic_of->generic_params;
	  bool all = true;
	  for (auto &gp : g->generic_params)
	    {
	      bool found = false;
	      for (size_t i = 0; i < tps.size () && i < t->elems.size (); i++)
		if (tps[i] == gp)
		  {
		    args.push_back (t->elems[i]);
		    found = true;
		  }
	      if (!found)
		all = false;
	    }
	  if (all)
	    return instantiate_fn (g, args, UNKNOWN_LOCATION);
	  /* Partially generic: return a template with the receiver
	     substitution recorded.  */
	  FnInfo *p = new FnInfo (*g);
	  p->instances.clear ();
	  std::vector<std::string> rest;
	  for (size_t i = 0; i < tps.size () && i < t->elems.size (); i++)
	    p->subst[tps[i]] = t->elems[i];
	  for (auto &gp : g->generic_params)
	    if (!p->subst.count (gp))
	      rest.push_back (gp);
	  p->generic_params = rest;
	  p->resolved = false;
	  p->params.clear ();
	  p->param_mut.clear ();
	  p->param_names.clear ();
	  p->symbol = g->symbol;
	  for (auto *a : t->elems)
	    p->symbol += "_" + a->cname;
	  p->n_recv_generics = 0;
	  p->sym_recv_args.clear ();
	  for (auto *a : t->elems)
	    p->sym_recv_args += (p->sym_recv_args.empty () ? "" : "__")
				+ symbol_type_name (a);
	  t->methods[name] = p;
	  return p;
	}
    }
  return nullptr;
}

static FnInfo *
find_method_as (VType *t, const std::string &name, VType **found_on,
		std::vector<std::string> *embed_path)
{
  if (!t)
    return nullptr;
  if (t->kind == TK_PTR)
    t = t->elem;
  VType *cur = t;
  while (cur)
    {
      if (FnInfo *f = method_on (cur, name))
	{
	  if (found_on)
	    *found_on = cur;
	  return f;
	}
      if (cur->kind == TK_ALIAS)
	{
	  resolve_alias (cur);
	  cur = cur->elem;
	  if (cur && cur->kind == TK_PTR)
	    cur = cur->elem;
	  continue;
	}
      break;
    }
  /* Embedded structs, also of what an alias of a reference refers to; but
     not for operators: as with the official compiler, those of an embedded
     struct do not compare or add the structs that embed it.  */
  VType *u = unalias (t);
  if (u && u->kind == TK_PTR)
    u = unalias (u->elem);
  bool is_operator = !name.empty () && !ISIDST (name[0]) && name[0] != '@';
  if (u && u->kind == TK_STRUCT && !is_operator)
    {
      resolve_struct (u);
      for (auto &fi : u->st->fields)
	/* But for an embedded alias of a reference, through which only
	   fields are promoted, as with the official compiler.  */
	if (fi.is_embed
	    && !(fi.type && fi.type->kind == TK_ALIAS
		 && unalias (fi.type)->kind == TK_PTR))
	  {
	    std::vector<std::string> sub;
	    FnInfo *f = find_method_as (fi.type, name, found_on, &sub);
	    if (f)
	      {
		if (embed_path)
		  {
		    embed_path->push_back (fi.name);
		    embed_path->insert (embed_path->end (), sub.begin (),
					sub.end ());
		  }
		return f;
	      }
	  }
    }
  /* Generic array and map methods from builtin.  */
  if (u && u->kind == TK_ARRAY && bt.array_struct)
    {
      if (FnInfo *f = method_on (bt.array_struct, name))
	{
	  if (found_on)
	    *found_on = bt.array_struct;
	  return f;
	}
    }
  return nullptr;
}

FnInfo *
find_method (VType *t, const std::string &name, VType **found_on,
	     std::vector<std::string> *embed_path)
{
  FnInfo *f = find_method_as (t, name, found_on, embed_path);
  if (f || name.empty ())
    return f;
  /* As with the official compiler, a method goes by its name with and
     without the `@` that it may be declared with.  */
  return find_method_as (t, name[0] == '@' ? name.substr (1) : "@" + name,
			 found_on, embed_path);
}

/* The method `next` of T itself, which makes it something to loop over: as
   with the official compiler, not that of a struct embedded in it.  */

FnInfo *
own_next (VType *t)
{
  std::vector<std::string> embeds;
  FnInfo *f = find_method (t, "next", nullptr, &embeds);
  return embeds.empty () ? f : nullptr;
}

ConstInfo *
find_const (Module *m, const std::string &name)
{
  if (!m)
    return nullptr;
  auto it = m->consts.find (name);
  return it == m->consts.end () ? nullptr : it->second;
}

/* ---------------------------------------------------------------------
   Integer constant expressions.  */

static long long parse_int_literal (const std::string &s, bool *ok);

long long
parse_int_text (const std::string &s, bool *ok)
{
  return parse_int_literal (s, ok);
}

static long long
parse_int_literal (const std::string &s, bool *ok)
{
  unsigned long long v = 0;
  int base = 10;
  size_t i = 0;
  if (s.size () > 2 && s[0] == '0')
    {
      if (s[1] == 'x')
	base = 16, i = 2;
      else if (s[1] == 'b')
	base = 2, i = 2;
      else if (s[1] == 'o')
	base = 8, i = 2;
    }
  for (; i < s.size (); i++)
    {
      int d;
      char c = s[i];
      if (c >= '0' && c <= '9')
	d = c - '0';
      else if (c >= 'a' && c <= 'f')
	d = c - 'a' + 10;
      else if (c >= 'A' && c <= 'F')
	d = c - 'A' + 10;
      else
	{
	  *ok = false;
	  return 0;
	}
      if (d >= base)
	{
	  *ok = false;
	  return 0;
	}
      v = v * base + d;
    }
  return (long long) v;
}

long long
const_int_value (Expr *e, const TypeCtx &ctx, bool *ok)
{
  if (!e)
    {
      *ok = false;
      return 0;
    }
  /* Values computed by compile-time evaluation.  */
  long long cv;
  if (ctfe_int_value (e, &cv))
    return cv;
  switch (e->kind)
    {
    case E_INT:
      return parse_int_literal (e->name, ok);
    case E_CHAR:
      {
	int len;
	return utf8_decode ((const unsigned char *) e->name.data (),
			    e->name.size (), &len);
      }
    case E_BOOL:
      return e->flag;
    case E_PAREN:
      return const_int_value (e->a, ctx, ok);
    case E_IF:
      /* `$if linux { 7 } $else { 10 }`: the value of the branch that the
	 target takes.  */
      if (e->is_comptime)
	for (IfBranch &br : e->ifs)
	  if (!br.cond || eval_static_condition (br.cond))
	    {
	      if (br.body && br.body->stmts.size () == 1
		  && br.body->stmts[0]->kind == S_EXPR)
		return const_int_value (br.body->stmts[0]->expr, ctx, ok);
	      break;
	    }
      *ok = false;
      return 0;
    case E_PREFIX:
      {
	long long v = const_int_value (e->a, ctx, ok);
	switch (e->op)
	  {
	  case T_MINUS: return -v;
	  case T_PLUS: return v;
	  case T_TILDE: return ~v;
	  case T_NOT: return !v;
	  default: *ok = false; return 0;
	  }
      }
    case E_INFIX:
      {
	long long a = const_int_value (e->a, ctx, ok);
	long long b = const_int_value (e->b, ctx, ok);
	if (!*ok)
	  return 0;
	switch (e->op)
	  {
	  case T_PLUS: return a + b;
	  case T_MINUS: return a - b;
	  case T_STAR: return a * b;
	  case T_SLASH: if (b == 0) { *ok = false; return 0; } return a / b;
	  case T_PERCENT: if (b == 0) { *ok = false; return 0; } return a % b;
	  case T_SHL: return b >= 64 ? 0 : (long long) ((unsigned long long) a << b);
	  case T_SHR: return b >= 64 ? 0 : a >> b;
	  case T_USHR: return b >= 64 ? 0 : (long long) ((unsigned long long) a >> b);
	  case T_AMP: return a & b;
	  case T_PIPE: return a | b;
	  case T_CARET: return a ^ b;
	  case T_POW:
	    {
	      long long r = 1;
	      for (long long i = 0; i < b; i++)
		r *= a;
	      return r;
	    }
	  default: *ok = false; return 0;
	  }
      }
    case E_IDENT:
      {
	Module *m = ctx.mod;
	ConstInfo *c = find_const (m, e->name);
	if (!c && comp.builtin)
	  c = find_const (comp.builtin, e->name);
	if (c && c->decl && !c->resolving)
	  {
	    c->resolving = true;
	    TypeCtx sub;
	    sub.mod = c->mod;
	    sub.file = c->decl->file;
	    long long v = const_int_value (c->decl->value, sub, ok);
	    c->resolving = false;
	    return v;
	  }
	*ok = false;
	return 0;
      }
    case E_ENUM_VAL:
      /* `.name` of an earlier value of the enum whose values these are,
	 as with the official compiler.  */
      if (enum_resolving)
	{
	  int i = enum_value_index (enum_resolving, e->name);
	  if (i >= 0)
	    {
	      if (enum_resolving->en->unknown[i])
		*ok = false;
	      return enum_resolving->en->values[i];
	    }
	}
      *ok = false;
      return 0;
    case E_SELECTOR:
      {
	/* mod.const or Enum.value or C.CONST.  */
	if (e->a && e->a->kind == E_IDENT)
	  {
	    Module *m = nullptr;
	    if (ctx.file)
	      {
		FileScope &fs = file_scope (ctx.file);
		auto it = fs.aliases.find (e->a->name);
		if (it != fs.aliases.end ())
		  m = it->second;
	      }
	    if (m)
	      {
		ConstInfo *c = find_const (m, e->name);
		if (c && !c->resolving)
		  {
		    c->resolving = true;
		    TypeCtx sub;
		    sub.mod = c->mod;
		    sub.file = c->decl->file;
		    long long v = const_int_value (c->decl->value, sub, ok);
		    c->resolving = false;
		    return v;
		  }
	      }
	  }
	/* Of an enum of another module too, `mod.Enum.value`.  */
	bool qual = e->a && e->a->kind == E_SELECTOR && e->a->a
		    && e->a->a->kind == E_IDENT;
	VType *t = qual ? lookup_type_name (e->a->a->name, e->a->name, ctx,
					    e->loc, true)
		   : e->a && e->a->kind == E_IDENT
		   ? lookup_type_name ("", e->a->name, ctx, e->loc, true)
		   : nullptr;
	if (t && unalias (t)->kind == TK_ENUM)
	  {
	    if (qual && t->mod != ctx.mod && t->decl && !t->decl->is_pub)
	      error_at (e->loc, "enum %<%s.%s%> is private",
			e->a->a->name.c_str (), e->a->name.c_str ());
	    t = unalias (t);
	    resolve_enum (t);
	    int i = enum_value_index (t, e->name);
	    if (i >= 0)
	      {
		if (t->en->unknown[i])
		  *ok = false;
		return t->en->values[i];
	      }
	  }
	*ok = false;
	return 0;
      }
    case E_CALL:
      {
	/* Casts such as int(x), u8(x).  */
	if (e->args.size () == 1 && e->a && e->a->kind == E_IDENT
	    && primitive_type (e->a->name))
	  return const_int_value (e->args[0], ctx, ok);
	*ok = false;
	return 0;
      }
    case E_COMPTIME_CALL:
      {
	/* $d('name', default): the -D value, or the default.  */
	if (e->name == "d" && e->args.size () == 2
	    && e->args[0]->kind == E_STRING
	    && (e->args[1]->kind == E_INT || e->args[1]->kind == E_CHAR
		|| e->args[1]->kind == E_BOOL))
	  {
	    auto it = opts.defines.find (e->args[0]->name);
	    if (it == opts.defines.end ())
	      return const_int_value (e->args[1], ctx, ok);
	    const std::string &val = it->second;
	    if (e->args[1]->kind == E_BOOL)
	      return val == "true" || val == "1";
	    if (e->args[1]->kind == E_CHAR)
	      {
		int len;
		return utf8_decode ((const unsigned char *) val.data (),
				    val.size (), &len);
	      }
	    if (!val.empty () && val[0] == '-')
	      return -parse_int_literal (val.substr (1), ok);
	    return parse_int_literal (val, ok);
	  }
	*ok = false;
	return 0;
      }
    case E_SIZEOF:
      {
	VType *t = nullptr;
	if (e->type)
	  t = resolve_type (e->type, ctx);
	if (!t || is_error (t))
	  {
	    *ok = false;
	    return 0;
	  }
	tree gt = gcc_type (t);
	if (!TYPE_SIZE_UNIT (gt) || !tree_fits_shwi_p (TYPE_SIZE_UNIT (gt)))
	  {
	    *ok = false;
	    return 0;
	  }
	return tree_to_shwi (TYPE_SIZE_UNIT (gt));
      }
    default:
      *ok = false;
      return 0;
    }
}

/* ---------------------------------------------------------------------
   Interface satisfaction.  */

bool
same_type (VType *a, VType *b)
{
  if (a == b || unalias (a) == unalias (b))
    return true;
  VType *ua = unalias (a), *ub = unalias (b);
  if (ua->kind != ub->kind)
    return false;
  /* As with the official compiler, function types are the same whatever
     aliases name them and their parts, and so are options and results
     of them.  */
  if (ua->kind == TK_FN)
    {
      bool unsafe_ab = false, unsafe_ba = false;
      return fn_types_compatible (ua, ub, &unsafe_ab)
	     && fn_types_compatible (ub, ua, &unsafe_ba) && !unsafe_ab
	     && !unsafe_ba;
    }
  /* In an option or a result, the official compiler takes the types of
     their parameters and results as they are named.  */
  if ((ua->kind == TK_OPTION || ua->kind == TK_RESULT) && ua->elem
      && ub->elem)
    {
      VType *ea = unalias (ua->elem), *eb = unalias (ub->elem);
      if (ea->kind != TK_FN || eb->kind != TK_FN)
	return same_type (ua->elem, ub->elem);
      if (ea->params.size () != eb->params.size () || ea->ret != eb->ret
	  || ea->param_mut != eb->param_mut)
	return false;
      for (size_t i = 0; i < ea->params.size (); i++)
	if (ea->params[i] != eb->params[i])
	  return false;
      return true;
    }
  return false;
}

/* The type of the field NAME of T, an array or a string, which interfaces may
   declare, as with the official compiler; null if it has none.  */

static VType *
builtin_field_type (VType *t, const std::string &name)
{
  if (t->kind == TK_ARRAY)
    {
      if (name == "data")
	return bt.voidptr;
      if (name == "flags" && bt.array_flags)
	return bt.array_flags;
      if (name == "len" || name == "cap" || name == "offset"
	  || name == "element_size")
	return bt.int_;
    }
  if (unalias (t)->kind == TK_STRING)
    {
      if (name == "str")
	return bt.byteptr;
      if (name == "len" || name == "is_lit")
	return bt.int_;
    }
  return nullptr;
}

/* Whether the method FD has a shared receiver or takes a shared argument.  */

bool
takes_shared_p (const FnDecl *fd)
{
  if (fd->receiver.is_shared)
    return true;
  for (auto &p : fd->sig.params)
    if (p.is_shared)
      return true;
  return false;
}

/* Add to PS the types of the parameters of F in the type that it has as a
   value, and to MUTS whether they are `mut`.  A shared one, which refers to
   the value and its lock, is of a type of its own, as that of a function
   literal is, and no `mut` one or reference to the value.  */

void
value_params (const FnInfo *f, std::vector<VType *> &ps,
	      std::vector<bool> &muts)
{
  const FnDecl *fd = f->decl ? f->decl
		     : f->generic_of ? f->generic_of->decl : nullptr;
  for (size_t i = 0; i < f->params.size (); i++)
    {
      bool shared = fd && i < fd->sig.params.size ()
		    && fd->sig.params[i].is_shared;
      ps.push_back (shared ? shared_of (f->params[i]) : f->params[i]);
      muts.push_back (!shared && f->param_mut[i]);
    }
}

/* Whether T is a generic interface without its type arguments, which, as
   with the official compiler, may be that of the values of maps and arrays,
   of results and of the variants of sums only, after reporting it at LOC.  */

bool
refuse_bare_iface (VType *t, location_t loc)
{
  VType *u = t ? unalias (t) : nullptr;
  if (u && u->kind == TK_OPTION && u->elem)
    u = unalias (u->elem);
  if (!u || u->kind != TK_IFACE || !u->is_generic_template)
    return false;
  error_at (loc, "generic interface %qs needs type arguments here, as in "
		 "%<%s[int]%>", u->name.c_str (), u->name.c_str ());
  return true;
}

/* Whether the interface T embeds the interface IFACE, itself or through
   those that it embeds.  */

bool
iface_embeds_p (VType *t, VType *iface, int depth)
{
  resolve_iface (t);
  if (depth < 100)
    for (VType *e : t->iface->embeds)
      if (unalias (e) == iface || iface_embeds_p (unalias (e), iface, depth + 1))
	return true;
  return false;
}

/* Whether the parameters PS of a method, passed by reference where MUTS says
   so, are those of the method M of an interface.  */

static bool
same_params (const std::vector<VType *> &ps, const std::vector<bool> &muts,
	     const IfaceMethod &m)
{
  for (size_t i = 0; i < m.params.size (); i++)
    {
      bool a = i < muts.size () && muts[i];
      bool b = i < m.param_mut.size () && m.param_mut[i];
      /* A `mut` one refers to the argument, as a reference does, through
	 which a method may read what it could change.  The official compiler
	 also lets it change what it could read.  */
      if (a != b)
	{
	  VType *r = unalias (a ? m.params[i] : ps[i]);
	  if (r->kind != TK_PTR || !r->elem
	      || !same_type (r->elem, a ? ps[i] : m.params[i])
	      || (a && !flag_v_issue_compatible))
	    return false;
	  continue;
	}
      if (!same_type (ps[i], m.params[i])
	  && m.params[i]->kind != TK_GENERIC
	  /* As with the official compiler, a parameter may be of an
	     interface that implements the interface of the method's,
	     which method tables then convert arguments to.  */
	  && !(!a && unalias (ps[i])->kind == TK_IFACE
	       && unalias (m.params[i])->kind == TK_IFACE
	       && type_implements (ps[i], m.params[i])))
	return false;
    }
  return true;
}

/* Whether the interface T declares all that the interface IFACE does, alike,
   as with the official compiler.  */

static bool
iface_implements (VType *t, VType *iface, std::string *why)
{
  /* Two interfaces whose methods take values of themselves ask about each
     other again, which proves nothing.  */
  static std::set<std::pair<VType *, VType *> > asked;
  resolve_iface (t);
  if (t == iface)
    return true;
  std::pair<VType *, VType *> key (t, iface);
  if (!asked.insert (key).second)
    return false;
  std::string wrong;
  for (auto &m : iface->iface->methods)
    {
      const IfaceMethod *n = nullptr;
      for (auto &x : t->iface->methods)
	if (x.name == m.name)
	  n = &x;
      if (!n)
	wrong = "missing method `" + m.name + "`";
      else if (n->is_unsafe && !m.is_unsafe)
	wrong = "method `" + m.name + "` is @[unsafe], but that of the "
		"interface is not";
      else if (n->is_mut && !m.is_mut)
	wrong = "method `" + m.name + "` may change the value, but that of "
		"the interface is not in its `mut:` section";
      /* The official compiler does not mind.  */
      else if (m.is_mut && !n->is_mut && !flag_v_issue_compatible)
	wrong = "method `" + m.name + "` is not in a `mut:` section";
      else if (n->params.size () != m.params.size ())
	wrong = "method `" + m.name + "` has a different number of "
		"parameters";
      else if (!same_params (n->params, n->param_mut, m))
	wrong = "method `" + m.name + "` has different parameter types";
      else if (!same_type (n->ret, m.ret) && m.ret->kind != TK_GENERIC)
	wrong = "method `" + m.name + "` has a different return type";
      if (!wrong.empty ())
	break;
    }
  if (wrong.empty ())
    for (auto &f : iface->iface->fields)
      {
	const FieldInfo *g = nullptr;
	for (auto &x : t->iface->fields)
	  if (x.name == f.name)
	    g = &x;
	if (!g || !same_type (g->type, f.type))
	  wrong = "missing field `" + f.name + "`";
	/* Nor this, which makes a field that may only be read one that may
	   be written.  */
	else if (f.is_mut && !g->is_mut && !flag_v_issue_compatible)
	  wrong = "field `" + f.name + "` is not in a `mut:` section";
	if (!wrong.empty ())
	  break;
      }
  asked.erase (key);
  if (why && !wrong.empty ())
    *why = wrong;
  return wrong.empty ();
}

/* Whether the structs that PATH names, embedded one in the other from T on, are
   reached through a member of a union, which only unsafe code reads.  */

bool
embedded_in_union_p (VType *t, const std::vector<std::string> &path)
{
  for (auto &p : path)
    {
      VType *u = unalias (t), *next = nullptr;
      while (u->kind == TK_PTR && u->elem)
	u = unalias (u->elem);
      if (u->kind != TK_STRUCT || !u->st)
	return false;
      if (u->st->is_union && !u->is_c)
	return true;
      for (auto &fi : u->st->fields)
	if (fi.name == p)
	  next = fi.type;
      if (!next)
	return false;
      t = next;
    }
  return false;
}

bool
type_implements (VType *t, VType *iface, std::string *why, bool mut_arg)
{
  resolve_iface (iface);
  if (t->kind == TK_PTR)
    t = t->elem;
  if (t->kind == TK_IFACE)
    return iface_implements (t, iface, why);
  for (auto &m : iface->iface->methods)
    {
      std::vector<std::string> embeds;
      FnInfo *f = find_method (t, m.name, nullptr, &embeds);
      if (f && !flag_v_issue_compatible && embedded_in_union_p (t, embeds))
	{
	  if (why)
	    *why = "method `" + m.name + "` is that of a member of a union, "
		   "which only `unsafe` code reads";
	  return false;
	}
      /* `lock` is no `@lock` here, as with the official compiler.  */
      if (f && f->decl && plain_name (f->decl->name) == plain_name (m.name)
	  && f->decl->name != m.name)
	f = nullptr;
      /* As with the official compiler, the str() that every type has
	 satisfies a `str() string` of the interface.  */
      if (!f && m.name == "str" && m.params.empty () && !m.is_mut && m.ret
	  && unalias (m.ret) == unalias (bt.string))
	continue;
      if (!f)
	{
	  if (why)
	    *why = "missing method `" + m.name + "`";
	  return false;
	}
      /* As V's documentation has it, an @[unsafe] method implements
	 only an @[unsafe] method of the interface.  */
      FnDecl *fd = f->decl ? f->decl
		   : f->generic_of ? f->generic_of->decl : nullptr;
      if (fd && find_attr (fd->attrs, "unsafe") && !m.is_unsafe)
	{
	  if (why)
	    *why = "method `" + m.name + "` is @[unsafe], but that of the "
		   "interface is not";
	  return false;
	}
      /* Nor does a method that its module keeps private, for an interface
	 that it does not know of, implement that.  The official compiler
	 does not mind.  */
      if (fd && !fd->is_pub && !fd->is_operator && !flag_v_issue_compatible
	  && !private_implements_p (f->mod, iface->mod))
	{
	  if (why)
	    *why = "method `" + m.name + "` is private to module `"
		   + f->mod->path + "`";
	  return false;
	}
      /* Nor has an interface a value that is shared to give.  */
      if (fd && takes_shared_p (fd))
	{
	  if (why)
	    *why = "method `" + m.name + "` takes a `shared` value";
	  return false;
	}
      /* As with the official compiler, a method that may change its receiver
	 is none of an interface that does not say so, but for an argument
	 that is `mut`.  */
      if (fd && fd->receiver.is_mut && !m.is_mut && !mut_arg)
	{
	  if (why)
	    *why = "method `" + m.name + "` has a `mut` receiver, but that of "
		   "the interface is not in its `mut:` section";
	  return false;
	}
      if (f->is_generic && f->generic_params.size () > 0 && !f->generic_of)
	continue;
      resolve_fn (f);
      if (f->params.size () != m.params.size ())
	{
	  if (why)
	    *why = "method `" + m.name + "` has a different number of "
		   "parameters";
	  return false;
	}
      if (!same_params (f->params, f->param_mut, m))
	{
	  if (why)
	    *why = "method `" + m.name + "` has different parameter types";
	  return false;
	}
      /* As with the official compiler, the result of a method of a generic
	 interface without its type arguments is not any type.  */
      if (!same_type (f->ret, m.ret)
	  && (m.ret->kind != TK_GENERIC || iface->is_generic_template))
	{
	  if (why)
	    *why = "method `" + m.name + "` has a different return type";
	  return false;
	}
      /* V's documentation has the methods of the `mut:` section of an
	 interface implemented with `mut` receivers; the official compiler
	 takes any receiver.  */
      if (m.is_mut && !f->recv_mut && !f->recv_ptr
	  && !flag_v_issue_compatible)
	{
	  if (why)
	    *why = "method `" + m.name + "` must have a `mut` receiver";
	  return false;
	}
    }
  VType *u = unalias (t);
  /* The fields of an alias of a reference are those of what it refers
     to, as with the official compiler.  */
  if (u->kind == TK_PTR && u->elem)
    u = unalias (u->elem);
  for (auto &fi : iface->iface->fields)
    {
      bool found = false, changes = true, hidden = false, overlaid = false;
      std::string private_to;
      /* Not the fields of the `mut:' section, through which an array could
	 be made longer than its elements.  */
      if (VType *ft = fi.is_mut ? nullptr : builtin_field_type (t, fi.name))
	found = same_type (ft, fi.type)
		|| (ft == bt.byteptr && unalias (fi.type)->kind == TK_VOIDPTR);
      if (u->kind == TK_STRUCT)
	{
	  /* The field that the name stands for in the struct, whose place in
	     it method tables have: its own, or else that of the first
	     struct embedded in it that has one.  */
	  VType *owner = u;
	  std::function<const FieldInfo *(VType *)> named
	    = [&] (VType *s) -> const FieldInfo * {
		resolve_struct (s);
		bool overlays = s->st->is_union && !s->is_c;
		for (auto &f : s->st->fields)
		  if (f.name == fi.name)
		    {
		      owner = s;
		      overlaid |= overlays;
		      return &f;
		    }
		for (auto &f : s->st->fields)
		  if (f.is_embed && unalias (f.type)->kind == TK_STRUCT)
		    if (const FieldInfo *g = named (unalias (f.type)))
		      {
			overlaid |= overlays;
			return g;
		      }
		return nullptr;
	      };
	  if (const FieldInfo *f = named (u))
	    {
	      found = same_type (f->type, fi.type);
	      changes = f->is_mut || f->is_global;
	      hidden = !f->is_pub && !f->is_global && !owner->is_c
		       && !owner->in_c_struct && !flag_v_issue_compatible
		       && !private_implements_p (owner->mod, iface->mod);
	      if (hidden)
		private_to = owner->mod->path;
	    }
	}
      if (found && overlaid && !flag_v_issue_compatible)
	{
	  if (why)
	    *why = "field `" + fi.name + "` is in a union, which only "
		   "`unsafe` code reads";
	  return false;
	}
      if (found && hidden)
	{
	  if (why)
	    *why = "field `" + fi.name + "` is private to module `"
		   + private_to + "`";
	  return false;
	}
      if (!found)
	{
	  if (why)
	    *why = "missing field `" + fi.name + "`";
	  return false;
	}
      /* As with the official compiler, what the interface may change is
	 mutable.  */
      if (fi.is_mut && !changes)
	{
	  if (why)
	    *why = "field `" + fi.name + "` must be mutable";
	  return false;
	}
    }
  return true;
}

} // namespace vfe
