/* backtrace.c -- The stack trace of V panics, on hosted targets.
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

/* A panic report ends, as V's documentation shows, with the process and
   thread ids and the functions that led to the panic, innermost first;
   with their .v lines when the program has debug information:

     V panic: boom 3
          at: p.v:3 in main.inner()
         pid: 0x2d72
         tid: 0x2d72

     inner()
     middle()
     main()
     (build with `-g` to see the .v line of every frame)

   The stack is recorded when the panic starts, before deferred code runs,
   with GCC's unwinder.  Function names and lines come from addr2line, or
   on Darwin from atos, run on the executable; without them, the frames are
   written as addresses.  */

#include "config.h"
#include "v.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <unistd.h>
#include <unwind.h>
#ifdef __APPLE__
#include <dlfcn.h>
#include <mach-o/dyld.h>
#else
#include <link.h>
#endif

#define MAX_FRAMES 64

static void *frames[MAX_FRAMES];
static int n_frames;

/* Set by __v_rt_init when the program was compiled with -g.  */
extern int __v_debug_build;

/* The return addresses of the frames of the stack, innermost first.  The
   run time's own frames are named __v_ so that the report leaves them
   out.  */

typedef struct
{
  void **fr;
  int n, max;
} unwind_state;

static _Unwind_Reason_Code
__v_unwind_frame (struct _Unwind_Context *ctx, void *data)
{
  unwind_state *s = (unwind_state *) data;
  uintptr_t ip = _Unwind_GetIP (ctx);
  if (ip == 0 || s->n >= s->max)
    return _URC_END_OF_STACK;
  s->fr[s->n++] = (void *) ip;
  return _URC_NO_REASON;
}

static int __attribute__ ((noinline))
__v_unwind_frames (void **fr, int max)
{
  unwind_state s = { fr, 0, max };
  _Unwind_Backtrace (__v_unwind_frame, &s);
  return s.n;
}

void
__v_panic_capture (void)
{
  n_frames = __v_unwind_frames (frames, MAX_FRAMES);
}

/* V's name of the function whose symbol is SYM: main__inner is inner,
   mod__Type__method is mod.Type.method.  */

static void
v_name (const char *sym, char *out, size_t size)
{
  const char *s = sym;
  /* The symbol, or the name in the debug information.  */
  if (strncmp (s, "main__", 6) == 0)
    s += 6;
  else if (strncmp (s, "main.", 5) == 0)
    s += 5;
  size_t o = 0;
  for (; *s && o + 2 < size; s++)
    {
      if (s[0] == '_' && s[1] == '_' && s != sym)
	{
	  out[o++] = '.';
	  s++;
	}
      else
	out[o++] = *s;
    }
  out[o] = 0;
}

static void
write_str (const char *s)
{
  __v_glue_write (2, s, strlen (s));
}

/* Which frames are in the executable, the only object whose functions
   the report names, and the addresses that addr2line or atos takes.  */

#ifdef __APPLE__

static uintptr_t main_header;

static int
in_main_program (uintptr_t pc)
{
  if (!main_header)
    main_header = (uintptr_t) _dyld_get_image_header (0);
  Dl_info info;
  return dladdr ((void *) pc, &info) && (uintptr_t) info.dli_fbase
					    == main_header;
}

/* atos takes the run-time addresses, given where the executable is.  */
static int
symbolizer_command (char *cmd, size_t size, const char *exe)
{
  if (!main_header)
    main_header = (uintptr_t) _dyld_get_image_header (0);
  return snprintf (cmd, size, "atos -o '%s' -l 0x%lx", exe,
		   (unsigned long) main_header);
}

static uintptr_t
symbolizer_address (uintptr_t pc)
{
  return pc;
}

#else

/* The load bias of the executable and the extent of its segments.  */
static uintptr_t main_bias, main_lo, main_hi;
static int main_found;

static int
find_main (struct dl_phdr_info *info, size_t size, void *data)
{
  (void) size;
  (void) data;
  /* The first object is the executable.  */
  main_bias = info->dlpi_addr;
  main_lo = (uintptr_t) -1;
  main_hi = 0;
  for (int i = 0; i < info->dlpi_phnum; i++)
    if (info->dlpi_phdr[i].p_type == PT_LOAD)
      {
	uintptr_t lo = info->dlpi_addr + info->dlpi_phdr[i].p_vaddr;
	uintptr_t hi = lo + info->dlpi_phdr[i].p_memsz;
	if (lo < main_lo)
	  main_lo = lo;
	if (hi > main_hi)
	  main_hi = hi;
      }
  main_found = 1;
  return 1;
}

static int
in_main_program (uintptr_t pc)
{
  if (!main_found)
    dl_iterate_phdr (find_main, NULL);
  return main_found && pc >= main_lo && pc < main_hi;
}

/* addr2line takes the addresses of the executable's file.  */
static int
symbolizer_command (char *cmd, size_t size, const char *exe)
{
  return snprintf (cmd, size, "addr2line -f -e '%s'", exe);
}

static uintptr_t
symbolizer_address (uintptr_t pc)
{
  return pc - main_bias;
}

#endif

/* Reads the next frame from the output of the symbolizer P: its function
   in FN and its location in LOC, "??" when unknown.  addr2line writes the
   function and the location on lines of their own, atos "FN (in EXE)
   (FILE:LINE)" or "FN (in EXE) + OFFSET".  */

static int
read_frame (FILE *p, char *fn, size_t fn_size, char *loc, size_t loc_size)
{
#ifdef __APPLE__
  char line[1024];
  if (!fgets (line, sizeof line, p))
    return 0;
  line[strcspn (line, "\n")] = 0;
  char *in = strstr (line, " (in ");
  snprintf (loc, loc_size, "??");
  if (!in)
    {
      snprintf (fn, fn_size, "??");
      return 1;
    }
  *in = 0;
  snprintf (fn, fn_size, "%s", line);
  char *open = strrchr (in + 1, '(');
  if (open && strchr (open, ':') && open > strchr (in + 1, ')'))
    {
      char *close = strchr (open, ')');
      if (close)
	*close = 0;
      snprintf (loc, loc_size, "%s", open + 1);
    }
  return 1;
#else
  if (!fgets (fn, (int) fn_size, p) || !fgets (loc, (int) loc_size, p))
    return 0;
  fn[strcspn (fn, "\n")] = 0;
  loc[strcspn (loc, "\n")] = 0;
  return 1;
#endif
}

/* Writes the V functions of the frames FR[0..NF), innermost first,
   without the first SKIP of them: their names, from addr2line, and with
   -g their lines, or the addresses without addr2line.  */

static bool
print_frames (void **fr, int nf, int skip)
{
  char buf[PATH_MAX + 64];
  /* The frames in the executable, for addr2line or atos.  */
  char exe[PATH_MAX];
  if (__v_exe_path (exe) <= 0 || strchr (exe, '\''))
    return false;
  char cmd[8192];
  int len = symbolizer_command (cmd, sizeof cmd, exe);
  int n = 0;
  for (int i = 0; i < nf && len < (int) sizeof cmd - 40; i++)
    {
      uintptr_t pc = (uintptr_t) fr[i] - 1;
      if (!in_main_program (pc))
	continue;
      len += snprintf (cmd + len, sizeof cmd - len, " 0x%lx",
		       (unsigned long) symbolizer_address (pc));
      n++;
    }
  FILE *p = n ? popen (cmd, "r") : NULL;
  int named = 0;
  if (p)
    {
      char fn[512], loc[1024];
      while (read_frame (p, fn, sizeof fn, loc, sizeof loc))
	{
	  if (strcmp (fn, "??") == 0)
	    continue;
	  named++;
	  /* The run time's own frames, and what is below main.  */
	  if (strncmp (fn, "__v_", 4) == 0)
	    continue;
	  if (strcmp (fn, "main") == 0 || fn[0] == '_')
	    break;
	  /* The builtin module's wrappers of __v_backtrace_print.  */
	  if (strncmp (fn, "builtin__print_backtrace", 24) == 0)
	    continue;
	  if (skip > 0)
	    {
	      skip--;
	      continue;
	    }
	  char name[512];
	  v_name (fn, name, sizeof name);
	  write_str (name);
	  write_str ("()\n");
	  if (__v_debug_build && strncmp (loc, "??", 2) != 0)
	    {
	      /* Drop the discriminator addr2line may add.  */
	      char *d = strstr (loc, " (discriminator");
	      if (d)
		*d = 0;
	      write_str ("\t");
	      write_str (loc);
	      write_str ("\n");
	    }
	}
      pclose (p);
    }
  if (!named)
    {
      /* No addr2line: the addresses.  */
      for (int i = 0; i < nf; i++)
	{
	  snprintf (buf, sizeof buf, "%s() [%p]\n", exe, fr[i]);
	  write_str (buf);
	}
      return true;
    }
  if (!__v_debug_build)
    write_str ("(build with `-g` to see the .v line of every frame)\n");
  return true;
}

void
__v_panic_report (void)
{
  char buf[512];
  snprintf (buf, sizeof buf, "    pid: 0x%lx\n    tid: 0x%lx\n\n",
	    (unsigned long) getpid (), (unsigned long) __v_gettid ());
  write_str (buf);
  if (n_frames <= 0)
    return;
  print_frames (frames, n_frames, 0);
}

/* print_backtrace and print_backtrace_skipping_top_frames: the V
   functions that called the caller, innermost first, without the first
   SKIP of them.  Returns whether it could print them.  */

bool
__v_backtrace_print (v_int skip)
{
  void *fr[MAX_FRAMES];
  int n = __v_unwind_frames (fr, MAX_FRAMES);
  return n > 0 && print_frames (fr, n, (int) skip);
}
