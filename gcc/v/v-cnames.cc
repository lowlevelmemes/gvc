/* v-cnames.cc -- Names of the C library that V code does not use freely.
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
#include "v-lower.h"

namespace vfe {

/* Functions that read or write memory as far as their arguments say, or that
   give memory back, so that what calls them has to know better.  */

static const char *const memory_functions[] = {
  "bcopy", "bzero", "free", "fscanf", "gets", "longjmp", "memccpy", "memchr",
  "memcmp", "memcpy", "memmem", "memmove", "memset", "mprotect", "mremap",
  "munmap", "realloc", "reallocarray", "reallocf", "scanf", "setjmp",
  "siglongjmp", "sigsetjmp", "snprintf", "sprintf", "sscanf", "stpcpy",
  "strcat", "strchr", "strcmp", "strcpy", "strdup", "strlen", "strncat",
  "strncmp", "strncpy", "strndup", "strnlen", "strrchr", "strstr", "strtok",
  "strtok_r", "vscanf", "vsnprintf", "vsprintf", "vsscanf", nullptr
};

/* Further functions of the C library that the run time, the collector and the
   library itself call, and its variables.  */

static const char *const library_names[] = {
  "_exit", "abort", "access", "aligned_alloc", "atexit", "brk", "calloc",
  "clock_gettime", "close", "dl_iterate_phdr", "dlopen", "dlsym", "dup",
  "dup2", "environ", "errno", "execve", "exit", "fclose", "fcntl", "fflush",
  "fopen", "fork", "fprintf", "fputc", "fputs", "fread", "fstat", "fwrite",
  "getcwd", "getenv", "getpid", "getrlimit", "gettimeofday", "ioctl",
  "isatty", "kill", "localtime_r", "lseek", "madvise", "main", "malloc",
  "mmap", "nanosleep", "open", "pipe", "poll", "posix_memalign", "printf",
  "pthread_attr_init", "pthread_cond_broadcast", "pthread_cond_init",
  "pthread_cond_signal", "pthread_cond_timedwait", "pthread_cond_wait",
  "pthread_create", "pthread_detach", "pthread_exit", "pthread_getspecific",
  "pthread_join", "pthread_key_create", "pthread_kill", "pthread_mutex_init",
  "pthread_mutex_lock", "pthread_mutex_trylock", "pthread_mutex_unlock",
  "pthread_once", "pthread_self", "pthread_setspecific", "pthread_sigmask",
  "putenv", "puts", "raise", "read", "sbrk", "sched_yield", "select",
  "sem_init", "sem_post", "sem_wait", "setenv", "sigaction", "sigaltstack",
  "signal", "sigprocmask", "stat", "stderr", "stdin", "stdout", "strerror",
  "strtol", "strtoul", "syscall", "sysconf", "unsetenv", "usleep", "valloc",
  "vfprintf", "vprintf", "wait", "waitpid", "write", nullptr
};

static bool
in_table (const char *const *table, const std::string &name)
{
  for (; *table; table++)
    if (name == *table)
      return true;
  return false;
}

bool
c_memory_function_p (const std::string &name)
{
  return in_table (memory_functions, name);
}

/* An exported function or global replaces one of the C library of the same
   name, for the whole program: for the run time, which relies on it, too.
   The official compiler leaves that to the programmer.  Freestanding programs
   have no other C library than what they export.  */

void
check_export_name (const std::string &name, location_t loc)
{
  if (opts.freestanding)
    return;
  auto starts = [&] (const char *s) {
    return name.compare (0, strlen (s), s) == 0;
  };
  if (starts ("__v_") || starts ("GC_") || starts ("_Unwind_")
      || in_table (memory_functions, name) || in_table (library_names, name))
    stricter_rule (loc, Upstream::none, "exporting %qs replaces that of the "
		   "C library or of the V run time in the whole program, "
		   "which is only allowed for %<@[unsafe]%> functions",
		   name.c_str ());
}

/* Report the functions and globals of the program that are exported by a name
   that something else in it has: the linker gives the one for the other where a
   module makes the other too, as it does for the instances of generic
   functions, or where one of them is @[weak].  */

void
check_exports ()
{
  if (flag_v_issue_compatible)
    return;
  /* What has each name: its type, and its name in messages.  */
  std::map<std::string, std::pair<std::string, std::string> > known;
  auto check = [&] (Module *m, const std::string &name, location_t loc,
		    const std::string &what, const std::string &type) {
    for (auto &kv : comp.modules)
      {
	const std::string pre = kv.second->cprefix + "__";
	if (kv.second != m && pre.size () > 2
	    && name.compare (0, pre.size (), pre) == 0)
	  {
	    stricter_rule (loc, Upstream::none, "the exported name %qs may be "
			   "that of something of the module %qs",
			   name.c_str (), kv.first.c_str ());
	    return;
	  }
      }
    auto it = known.find (name);
    if (it == known.end ())
      known[name] = std::make_pair (type, what);
    else if (it->second.first != type)
      stricter_rule (loc, Upstream::none, "%qs is exported as %qs, as %qs is, "
		     "which has another type", what.c_str (), name.c_str (),
		     it->second.second.c_str ());
  };
  for (auto &kv : comp.modules)
    {
      Module *m = kv.second;
      for (FnInfo *f : m->all_fns)
	{
	  const Attr *exp = f->decl ? find_attr (f->decl->attrs, "export")
				    : nullptr;
	  if (!exp || !f->decl->body || f->is_generic
	      || find_attr (f->decl->attrs, "unsafe"))
	    continue;
	  resolve_fn (f);
	  std::string type = "fn(";
	  if (f->recv)
	    type += (f->recv_ptr ? "&" : "") + type_identity (f->recv) + ",";
	  for (size_t i = 0; i < f->params.size (); i++)
	    type += (f->param_mut[i] ? "&" : "") + type_identity (f->params[i])
		    + ",";
	  check (m, exp->arg, f->decl->loc, m->path + "." + f->name,
		 type + ")" + type_identity (f->ret));
	}
      for (auto &g : m->globals)
	{
	  GlobalDecl *gd = g.second->decl;
	  const Attr *exp = gd ? find_attr (gd->attrs, "export") : nullptr;
	  if (!exp || g.second->is_c_extern)
	    continue;
	  find_global (m, g.first);
	  if (g.second->type && !is_error (g.second->type))
	    check (m, exp->arg, gd->loc, m->path + "." + g.first,
		   "global " + type_identity (g.second->type));
	}
    }
}

/* Sections that mean something to the linker, the loader or the run time of
   C, which run what some of them hold; and those of data and of code, where
   only these belong.  Names are compared up to the second dot.  */

static const char *const special_sections[] = {
  ".ctors", ".dtors", ".dynamic", ".dynstr", ".dynsym", ".eh_frame",
  ".eh_frame_hdr", ".fini", ".fini_array", ".gcc_except_table", ".got",
  ".init", ".init_array", ".interp", ".jcr", ".openbsd", ".plt",
  ".preinit_array", ".rodata", ".tbss", ".tdata", ".tm_clone_table", nullptr
};

/* The attribute of a function, or of a global, at LOC puts it in section
   NAME.  */

void
check_section_name (const std::string &name, bool function, location_t loc)
{
  if (opts.freestanding)
    return;
  std::string base = name.substr (0, name.find ('.', 1));
  auto has = [&] (const char *s) {
    return name.find (s) != std::string::npos;
  };
  bool bad = in_table (special_sections, base)
	     || has ("__mod_init_func") || has ("__mod_term_func")
	     || has ("__init_offsets") || has ("__interpose");
  if (function)
    bad = bad || base == ".data" || base == ".bss" || has ("__DATA");
  else
    bad = bad || base == ".text" || has ("__TEXT");
  if (!bad)
    return;
  if (function)
    stricter_rule (loc, Upstream::none, "section %qs is not one for "
		   "functions of a program that an operating system loads; "
		   "only an %<@[unsafe]%> function can be put there",
		   name.c_str ());
  else
    stricter_rule (loc, Upstream::none, "section %qs is not one for "
		   "globals of a program that an operating system loads; only "
		   "a global with an initializer in %<unsafe%> can be put "
		   "there", name.c_str ());
}

} // namespace vfe
