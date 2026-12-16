/* glue-io.c -- Hosted input and output glue of the V run time.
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

#include "config.h"
#include "v.h"
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>

void
__v_glue_write (int fd, const void *buf, size_t len)
{
  const char *p = (const char *) buf;
  while (len > 0)
    {
      ssize_t n = write (fd, p, len);
      if (n < 0)
	{
	  if (errno == EINTR)
	    continue;
	  return;
	}
      p += n;
      len -= (size_t) n;
    }
}

long
__v_glue_read (int fd, void *buf, size_t len)
{
  for (;;)
    {
      ssize_t n = read (fd, buf, len);
      if (n < 0 && errno == EINTR)
	continue;
      return (long) n;
    }
}

void
__v_glue_exit (int code)
{
  exit (code);
}

/* Hosted programs report the stack of their panics: link backtrace.c,
   which the core run time refers to weakly.  */
extern void __v_panic_report (void);
void (*const __v_panic_report_link) (void) = __v_panic_report;
