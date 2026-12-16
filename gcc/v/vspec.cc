/* vspec.cc -- Specific flags and argument handling of the V front end.
   Copyright (C) 2026 Free Software Foundation, Inc.

GCC is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 3, or (at your option)
any later version.

GCC is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with GCC; see the file COPYING3.  If not see
<http://www.gnu.org/licenses/>.  */

#include "config.h"
#include "system.h"
#include "coretypes.h"
#include "opt-suggestions.h"
#include "gcc.h"
#include "tm.h"
#include "opts.h"

/* How to link with libv, the V run-time library.  */
enum libv_link_mode
{
  LIBV_NOLINK,
  LIBV_STATIC,
  LIBV_DYNAMIC
};

static enum libv_link_mode libv_link = LIBV_STATIC;

/* With -ffreestanding, link libvcore, the run time without the C library
   and with optional glue functions, instead of libv.  */
static bool freestanding = false;
static bool nostdlib_seen = false;

/* This bit is set if they did `-lc'.  */
#define WITHLIBC (1 << 1)
/* Skip this option.  */
#define SKIPOPT (1 << 2)

void
lang_specific_driver (struct cl_decoded_option **in_decoded_options,
		      unsigned int *in_decoded_options_count,
		      int *in_added_libraries)
{
  unsigned int i, j;
  struct cl_decoded_option *new_decoded_options;
  const struct cl_decoded_option *saw_libc = 0;
  int *args;
  int static_link = 0;
  int shared_libgcc = 1;
  unsigned int argc;
  struct cl_decoded_option *decoded_options;
  int added_libraries;
  unsigned int num_args;
  bool saw_input = false;

  argc = *in_decoded_options_count;
  decoded_options = *in_decoded_options;
  added_libraries = *in_added_libraries;

  args = XCNEWVEC (int, argc);

  for (i = 1; i < argc; i++)
    {
      const char *arg = decoded_options[i].arg;

      switch (decoded_options[i].opt_index)
	{
	case OPT__help:
	case OPT__help_:
	  /* Let gcc.cc handle this.  */
	  *in_added_libraries = 0;
	  return;

	case OPT_c:
	case OPT_E:
	case OPT_M:
	case OPT_MM:
	case OPT_fsyntax_only:
	case OPT_S:
	  libv_link = LIBV_NOLINK;
	  break;

	case OPT_ffreestanding:
	  freestanding = true;
	  break;

	case OPT_fhosted:
	  freestanding = false;
	  break;

	case OPT_nostdlib:
	case OPT_nodefaultlibs:
	  /* A freestanding program still links libvcore, its V run time,
	     unless -nolibv.  */
	  nostdlib_seen = true;
	  break;

	case OPT_nolibv:
	  libv_link = LIBV_NOLINK;
	  break;

	case OPT_l:
	  if (strcmp (arg, "c") == 0)
	    args[i] |= WITHLIBC;
	  break;

	case OPT_static:
	  static_link = 1;
	  break;

	case OPT_static_libgcc:
	  shared_libgcc = 0;
	  break;

	case OPT_static_libv:
	  if (libv_link != LIBV_NOLINK)
	    libv_link = LIBV_STATIC;
#ifdef HAVE_LD_STATIC_DYNAMIC
	  args[i] |= SKIPOPT;
#endif
	  break;

	case OPT_shared_libv:
	  if (libv_link != LIBV_NOLINK)
	    libv_link = LIBV_DYNAMIC;
	  args[i] |= SKIPOPT;
	  break;

	case OPT_SPECIAL_input_file:
	  saw_input = true;
	  break;
	}
    }

  if (!saw_input || (nostdlib_seen && !freestanding))
    libv_link = LIBV_NOLINK;

#ifndef ENABLE_SHARED_LIBGCC
  shared_libgcc = 0;
#endif

  /* Make sure to have room for the trailing NULL argument and for
     `-Wl,-Bstatic -lv -Wl,-Bdynamic'.  */
  num_args = argc + shared_libgcc + 10;
  new_decoded_options = XNEWVEC (struct cl_decoded_option, num_args);

  i = 0;
  j = 0;

  /* Copy the 0th argument, i.e., the name of the program itself.  */
  new_decoded_options[j++] = decoded_options[i++];

  while (i < argc)
    {
      new_decoded_options[j] = decoded_options[i];

      if (!saw_libc && (args[i] & WITHLIBC))
	{
	  --j;
	  saw_libc = &decoded_options[i];
	}

      if ((args[i] & SKIPOPT) != 0)
	--j;

      i++;
      j++;
    }

  if (libv_link != LIBV_NOLINK)
    {
#ifdef HAVE_LD_STATIC_DYNAMIC
      if (libv_link == LIBV_STATIC && !static_link)
	{
	  generate_option (OPT_Wl_, LD_STATIC_OPTION, 1, CL_DRIVER,
			   &new_decoded_options[j++]);
	  added_libraries++;
	}
#endif
      generate_option (OPT_l, freestanding ? "vcore" : "v", 1, CL_DRIVER,
		       &new_decoded_options[j++]);
      /* libvcore needs libgcc (128-bit arithmetic, soft float...), which
	 -nostdlib leaves out.  */
      if (freestanding)
	generate_option (OPT_l, "gcc", 1, CL_DRIVER,
			 &new_decoded_options[j++]);
      added_libraries++;
#ifdef HAVE_LD_STATIC_DYNAMIC
      if (libv_link == LIBV_STATIC && !static_link)
	{
	  generate_option (OPT_Wl_, LD_DYNAMIC_OPTION, 1, CL_DRIVER,
			   &new_decoded_options[j++]);
	  added_libraries++;
	}
#endif
    }

  if (saw_libc)
    new_decoded_options[j++] = *saw_libc;
  if (shared_libgcc && !static_link)
    generate_option (OPT_shared_libgcc, NULL, 1, CL_DRIVER,
		     &new_decoded_options[j++]);

  *in_decoded_options_count = j;
  *in_decoded_options = new_decoded_options;
  *in_added_libraries = added_libraries;
}

/* Called before linking.  Returns 0 on success and -1 on failure.  */

int
lang_specific_pre_link (void)
{
  if (libv_link != LIBV_NOLINK && !freestanding)
    do_spec ("%:include(libv.spec)");
  return 0;
}

/* Number of extra output files that lang_specific_pre_link may generate.  */

int lang_specific_extra_outfiles = 0;
