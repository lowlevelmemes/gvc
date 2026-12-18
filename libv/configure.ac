# Process this file with autoreconf to produce a configure script.
#   Copyright (C) 2026 Free Software Foundation, Inc.
#
# This file is free software; you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
# General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; see the file COPYING3.  If not see
# <http://www.gnu.org/licenses/>.

AC_INIT(package-unused, version-unused,,libv)
AC_CONFIG_SRCDIR(Makefile.am)
AC_CONFIG_HEADER(config.h)

AM_ENABLE_MULTILIB(, ..)
if test "${multilib}" = "yes"; then
  multilib_arg="--enable-multilib"
else
  multilib_arg=
fi

GCC_NO_EXECUTABLES

AC_USE_SYSTEM_EXTENSIONS

AC_CANONICAL_SYSTEM
target_alias=${target_alias-$host_alias}
AC_SUBST(target_alias)

AC_CANONICAL_HOST
ACX_NONCANONICAL_HOST
ACX_NONCANONICAL_TARGET
GCC_TOPLEV_SUBDIRS

AM_INIT_AUTOMAKE([1.15.1 no-define foreign no-dist -Wall -Wno-portability])

AH_TEMPLATE(PACKAGE, [Name of package])
AH_TEMPLATE(VERSION, [Version number of package])

AC_SYS_LARGEFILE

AC_ARG_WITH(cross-host,
[  --with-cross-host=HOST           Configuring with a cross compiler])

AC_MSG_CHECKING([for --enable-version-specific-runtime-libs])
AC_ARG_ENABLE(version-specific-runtime-libs,
[  --enable-version-specific-runtime-libs    Specify that runtime libraries should be installed in a compiler-specific directory ],
[case "$enableval" in
 yes) version_specific_libs=yes ;;
 no)  version_specific_libs=no ;;
 *)   AC_MSG_ERROR([Unknown argument to enable/disable version-specific libs]);;
 esac],
[version_specific_libs=no])
AC_MSG_RESULT($version_specific_libs)

toolexecdir=no
toolexeclibdir=no
case ${version_specific_libs} in
  yes)
    toolexecdir='$(libdir)/gcc/$(target_noncanonical)'
    toolexeclibdir='$(toolexecdir)/$(gcc_version)$(MULTISUBDIR)'
    ;;
  no)
    if test -n "$with_cross_host" &&
       test x"$with_cross_host" != x"no"; then
      toolexecdir='$(exec_prefix)/$(target_noncanonical)'
      toolexeclibdir='$(toolexecdir)/lib'
    else
      toolexecdir='$(libdir)/gcc-lib/$(target_noncanonical)'
      toolexeclibdir='$(libdir)'
    fi
    multi_os_directory=`$CC -print-multi-os-directory`
    case $multi_os_directory in
      .) ;; # Avoid trailing /.
      *) toolexeclibdir=$toolexeclibdir/$multi_os_directory ;;
    esac
    ;;
esac
AC_SUBST(toolexecdir)
AC_SUBST(toolexeclibdir)

AM_MAINTAINER_MODE

AC_PROG_CC
AM_PROG_AS
AC_SUBST(CFLAGS)

AC_CHECK_TOOL(AR, ar)
AC_CHECK_TOOL(NM, nm)
AC_CHECK_TOOL(RANLIB, ranlib, ranlib-not-found-in-path-error)
AC_PROG_MAKE_SET
AC_PROG_INSTALL

LT_INIT
ACX_LT_HOST_FLAGS
AM_CONDITIONAL([ENABLE_DARWIN_AT_RPATH], [test x$enable_darwin_at_rpath = xyes])
AC_SUBST(enable_shared)
AC_SUBST(enable_static)

AC_LANG([C])

GCC_BASE_VER

# Whether to build the parts of the runtime that need a hosted C library.
# A freestanding libv contains only the core run time; programs provide
# the glue functions declared in libv/runtime/v-glue.h themselves.
AC_ARG_ENABLE(hosted-libv,
AS_HELP_STRING([--disable-hosted-libv],
  [build only the freestanding core of the V run-time library]),
libv_hosted=$enableval,
[if test "x$with_headers" = xno || test "x$with_newlib" = xyes \
    && test "x$with_headers" = x; then
   libv_hosted=no
 else
   libv_hosted=yes
 fi])
case "$host_os" in
  elf* | none*) libv_hosted=no ;;
esac
AC_MSG_CHECKING([whether to build a hosted libv])
AC_MSG_RESULT($libv_hosted)
AM_CONDITIONAL(LIBV_HOSTED, [test "x$libv_hosted" = xyes])

SPEC_LIBV_DEPS=
if test "x$libv_hosted" = xyes; then
  AC_SEARCH_LIBS([pthread_create], [pthread])
  AC_SEARCH_LIBS([sqrt], [m])
  AC_CHECK_HEADERS([pthread.h sys/mman.h])
  SPEC_LIBV_DEPS="$LIBS"
fi

# Boehm's garbage collector.
AC_ARG_ENABLE(v-gc,
[AS_HELP_STRING([--enable-v-gc],
		[enable use of Boehm's garbage collector with the
		 GNU V run-time library (default: auto)])],,enable_v_gc=auto)
AC_ARG_WITH([target-bdw-gc],
[AS_HELP_STRING([--with-target-bdw-gc=PATHLIST],
		[specify prefix directory for installed bdw-gc package.
		 Equivalent to --with-target-bdw-gc-include=PATH/include
		 plus --with-target-bdw-gc-lib=PATH/lib])])
AC_ARG_WITH([target-bdw-gc-include],
[AS_HELP_STRING([--with-target-bdw-gc-include=PATHLIST],
		[specify directories for installed bdw-gc include files])])
AC_ARG_WITH([target-bdw-gc-lib],
[AS_HELP_STRING([--with-target-bdw-gc-lib=PATHLIST],
		[specify directories for installed bdw-gc library])])

use_bdw_gc=no
if test "x$libv_hosted" = xyes && test "x$enable_v_gc" != xno; then
  BDW_GC_CFLAGS=
  BDW_GC_LDFLAGS=
  if test "x$with_target_bdw_gc" != x; then
    BDW_GC_CFLAGS="-I$with_target_bdw_gc/include"
    BDW_GC_LDFLAGS="-L$with_target_bdw_gc/lib"
  fi
  if test "x$with_target_bdw_gc_include" != x; then
    BDW_GC_CFLAGS="-I$with_target_bdw_gc_include"
  fi
  if test "x$with_target_bdw_gc_lib" != x; then
    BDW_GC_LDFLAGS="-L$with_target_bdw_gc_lib"
  fi
  # The threads of V programs need the collector's support of threads,
  # which some systems, such as FreeBSD, keep in a library of its own.
  AC_MSG_CHECKING([for system boehm-gc with threads])
  save_CFLAGS=$CFLAGS
  save_LIBS=$LIBS
  system_bdw_gc_found=no
  for bdw_gc_lib in -lgc-threaded -lgc; do
    BDW_GC_LIBS="$BDW_GC_LDFLAGS $bdw_gc_lib"
    CFLAGS="$save_CFLAGS $BDW_GC_CFLAGS"
    LIBS="$save_LIBS $BDW_GC_LIBS"
    AC_LINK_IFELSE(
      [AC_LANG_PROGRAM([[#define GC_THREADS 1
#include <pthread.h>
#include <gc/gc.h>]],
	[[GC_init (); return GC_pthread_create (0, 0, 0, 0);]])],
      [system_bdw_gc_found=yes])
    if test x$system_bdw_gc_found = xyes; then
      break
    fi
  done
  CFLAGS=$save_CFLAGS
  LIBS=$save_LIBS
  if test x$system_bdw_gc_found = xyes; then
    AC_MSG_RESULT($bdw_gc_lib)
  else
    AC_MSG_RESULT(no)
  fi
  if test x$system_bdw_gc_found = xyes; then
    use_bdw_gc=yes
  elif test x$enable_v_gc = xyes; then
    AC_MSG_ERROR([usable system bdw-gc required but not found])
  else
    AC_MSG_WARN([usable system bdw-gc not found, building libv without garbage collection])
  fi
fi
if test "$use_bdw_gc" = yes; then
  LIBV_GCFLAGS='-DLIBV_WITH_GC=1'
  LIBV_BOEHM_GC_INCLUDES=$BDW_GC_CFLAGS
  LIBV_BOEHM_GC_LIBS=$BDW_GC_LIBS
  SPEC_LIBV_DEPS="$BDW_GC_LIBS $SPEC_LIBV_DEPS"
else
  LIBV_GCFLAGS=''
  LIBV_BOEHM_GC_INCLUDES=''
  LIBV_BOEHM_GC_LIBS=''
fi
AC_SUBST(LIBV_GCFLAGS)
AC_SUBST(LIBV_BOEHM_GC_INCLUDES)
AC_SUBST(LIBV_BOEHM_GC_LIBS)
AC_SUBST(SPEC_LIBV_DEPS)

extra_darwin_ldflags_libv=
AC_SUBST(extra_darwin_ldflags_libv)

AC_CONFIG_FILES([Makefile])
AC_CONFIG_FILES(libv.spec)
AC_MSG_NOTICE([libv has been configured.])
AC_OUTPUT
