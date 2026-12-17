## Makefile for the GNU V run-time library (libv).
## Process this file with automake to produce Makefile.in.
##   Copyright (C) 2026 Free Software Foundation, Inc.
##
## This file is free software; you can redistribute it and/or modify
## it under the terms of the GNU General Public License as published by
## the Free Software Foundation; either version 3 of the License, or
## (at your option) any later version.
##
## This program is distributed in the hope that it will be useful,
## but WITHOUT ANY WARRANTY; without even the implied warranty of
## MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
## GNU General Public License for more details.
##
## You should have received a copy of the GNU General Public License
## along with this program; see the file COPYING3.  If not see
## <http://www.gnu.org/licenses/>.

AUTOMAKE_OPTIONS = 1.8 foreign subdir-objects
ACLOCAL_AMFLAGS = -I .. -I ../config

MAKEOVERRIDES=

gcc_version := $(shell @get_gcc_base_ver@ $(top_srcdir)/../gcc/BASE-VER)

toolexeclibdir=@toolexeclibdir@
toolexecdir=@toolexecdir@

## The V library sources are installed where gvc looks for them.
vlibdir = $(libdir)/gcc/$(target_noncanonical)/$(gcc_version)

AM_CFLAGS = -I$(srcdir)/runtime -I. $(LIBV_GCFLAGS) $(LIBV_BOEHM_GC_INCLUDES) \
	-fno-strict-aliasing -funwind-tables -Wall
if !LIBV_HOSTED
AM_CFLAGS += -ffreestanding -DLIBV_FREESTANDING=1
endif

## Flags for compiling the V parts of the library with the new compiler.
VFLAGS = -nostdinc -I$(srcdir)/vlib
if !LIBV_HOSTED
VFLAGS += -ffreestanding
endif

toolexeclib_DATA = libv.spec
## libv is the run time of hosted programs.  libvcore, which the driver
## links instead with -ffreestanding, holds only the parts that need no C
## library, and references the optional glue functions weakly.
toolexeclib_LTLIBRARIES = libv.la libvcore.la

core_sources = \
	runtime/core.c \
	runtime/string.c \
	runtime/float.c \
	runtime/array.c \
	runtime/map.c \
	runtime/sync.c \
	runtime/panic.c \
	runtime/v.h \
	runtime/v-glue.h

hosted_sources = \
	runtime/glue-memory.c \
	runtime/glue-io.c \
	runtime/glue-thread.c \
	runtime/glue-time.c \
	runtime/hosted.c \
	runtime/ctfe.c \
	runtime/backtrace.c

libv_la_SOURCES = $(core_sources)
if LIBV_HOSTED
libv_la_SOURCES += $(hosted_sources)
endif

## V modules compiled into the library.

builtin_v = $(wildcard $(srcdir)/vlib/builtin/*.v)
math_v = $(wildcard $(srcdir)/vlib/math/*.v)
strings_v = $(wildcard $(srcdir)/vlib/strings/*.v)
strconv_v = $(wildcard $(srcdir)/vlib/strconv/*.v)
os_v = $(wildcard $(srcdir)/vlib/os/*.v)
time_v = $(wildcard $(srcdir)/vlib/time/*.v)
sync_v = $(wildcard $(srcdir)/vlib/sync/*.v)
rand_v = $(wildcard $(srcdir)/vlib/rand/*.v)

## Modules are only built when their sources exist.
have_module = $(if $(wildcard $(srcdir)/vlib/$(1)/*.v),v-$(1).lo)
V_CORE_MODULES = $(foreach m,builtin math strings strconv time sync rand,$(call have_module,$(m)))
V_HOSTED_MODULES = $(foreach m,os,$(call have_module,$(m)))
V_MODULES = $(V_CORE_MODULES)
if LIBV_HOSTED
V_MODULES += $(V_HOSTED_MODULES)
endif

LTVCOMPILE = $(LIBTOOL) --tag=CC $(AM_LIBTOOLFLAGS) $(LIBTOOLFLAGS) \
	--mode=compile $(CC) $(CFLAGS) $(VFLAGS)

v-builtin.lo: $(builtin_v)
	$(LTVCOMPILE) -c -o $@ $(builtin_v)
v-math.lo: $(math_v) v-builtin.lo
	$(LTVCOMPILE) -c -o $@ $(math_v)
## libvcore's math needs no C library.
v-math-core.lo: $(math_v) v-builtin.lo
	$(LTVCOMPILE) -ffreestanding -c -o $@ $(math_v)
v-strings.lo: $(strings_v) v-builtin.lo
	$(LTVCOMPILE) -c -o $@ $(strings_v)
v-strconv.lo: $(strconv_v) v-builtin.lo v-strings.lo
	$(LTVCOMPILE) -c -o $@ $(strconv_v)
v-os.lo: $(os_v) v-builtin.lo
	$(LTVCOMPILE) -c -o $@ $(os_v)
v-time.lo: $(time_v) v-builtin.lo v-strconv.lo
	$(LTVCOMPILE) -c -o $@ $(time_v)
v-sync.lo: $(sync_v) v-builtin.lo v-time.lo
	$(LTVCOMPILE) -c -o $@ $(sync_v)
v-rand.lo: $(rand_v) v-builtin.lo
	$(LTVCOMPILE) -c -o $@ $(rand_v)

libv_la_LIBADD = $(V_MODULES) $(LIBV_BOEHM_GC_LIBS)
libv_la_DEPENDENCIES = libv.spec $(V_MODULES)
libvcore_la_SOURCES = $(core_sources)
libvcore_la_CFLAGS = $(AM_CFLAGS) -DLIBV_CORE=1
V_CORE_ONLY_MODULES = $(subst v-math.lo,v-math-core.lo,$(V_CORE_MODULES))
libvcore_la_LIBADD = $(V_CORE_ONLY_MODULES)
libvcore_la_DEPENDENCIES = $(V_CORE_ONLY_MODULES)
libvcore_la_LDFLAGS = -version-info `grep -v '^\#' $(srcdir)/libtool-version` \
	$(lt_host_flags)
libv_la_LDFLAGS = -version-info `grep -v '^\#' $(srcdir)/libtool-version` \
	$(lt_host_flags)

## Install the V sources of the library modules, and the C sources of
## libvcore's run time, which freestanding programs that need code
## generation options of their own build themselves.
install-data-local:
	@for d in builtin math strings strconv os time sync rand; do \
	  if test -d $(srcdir)/vlib/$$d; then \
	    $(mkinstalldirs) $(DESTDIR)$(vlibdir)/vlib/$$d; \
	    for f in $(srcdir)/vlib/$$d/*.v; do \
	      test -f "$$f" || continue; \
	      $(INSTALL_DATA) $$f $(DESTDIR)$(vlibdir)/vlib/$$d/; \
	    done; \
	  fi; \
	done
	$(mkinstalldirs) $(DESTDIR)$(vlibdir)/vruntime
	@for f in $(core_sources); do \
	  $(INSTALL_DATA) $(srcdir)/$$f $(DESTDIR)$(vlibdir)/vruntime/; \
	done

uninstall-local:
	rm -rf $(DESTDIR)$(vlibdir)/vlib $(DESTDIR)$(vlibdir)/vruntime

CLEANFILES = v-*.lo v-*.o

include $(top_srcdir)/../multilib.am
