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

} // namespace vfe
