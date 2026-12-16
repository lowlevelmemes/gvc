/* glue-time.c -- Hosted clock glue of the V run time.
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
#include <time.h>
#include <errno.h>

int64_t
__v_glue_time_ns (void)
{
  struct timespec ts;
  clock_gettime (CLOCK_MONOTONIC, &ts);
  return (int64_t) ts.tv_sec * 1000000000 + ts.tv_nsec;
}

int64_t
__v_glue_wall_time_ns (void)
{
  struct timespec ts;
  clock_gettime (CLOCK_REALTIME, &ts);
  return (int64_t) ts.tv_sec * 1000000000 + ts.tv_nsec;
}

void
__v_glue_sleep_ns (int64_t ns)
{
  if (ns <= 0)
    return;
  struct timespec ts;
  ts.tv_sec = (time_t) (ns / 1000000000);
  ts.tv_nsec = (long) (ns % 1000000000);
  while (nanosleep (&ts, &ts) != 0 && errno == EINTR)
    ;
}

int
__v_glue_utc_offset (int64_t unix_seconds)
{
  time_t t = (time_t) unix_seconds;
  struct tm tm;
  if (!localtime_r (&t, &tm))
    return 0;
  struct tm g;
  if (!gmtime_r (&t, &g))
    return 0;
  /* The difference of the broken down times, as seconds.  */
  long d = (tm.tm_hour - g.tm_hour) * 3600L + (tm.tm_min - g.tm_min) * 60L
	   + (tm.tm_sec - g.tm_sec);
  int dd = tm.tm_yday - g.tm_yday;
  if (dd > 1 || dd < -1)
    dd = dd > 0 ? -1 : 1;
  return (int) (d + dd * 86400L);
}
