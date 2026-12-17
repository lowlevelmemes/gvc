/* hosted.c -- Operating system services for the V standard library
   modules of a hosted libv.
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
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <fcntl.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>

extern char **environ;

/* A NUL terminated copy of S, which V strings need not be.  */

static char *
cstr (v_string s)
{
  char *p = (char *) __v_alloc_noscan (s.len + 1);
  if (s.len)
    memcpy (p, s.str, s.len);
  p[s.len] = 0;
  return p;
}

/* A V copy of the C string S, which the C library may change or free
   (readdir, strerror) or which may be on the stack.  */

static v_string
vstr (const char *s)
{
  return s ? __v_string_from_bytes (s, (v_int) strlen (s))
	   : __v_string_from_cstr (s);
}

static v_array
string_array (void)
{
  return __v_array_new (0, 0, sizeof (v_string), 0);
}

static void
push_string (v_array *a, v_string s)
{
  __v_array_push (a, &s, sizeof (v_string));
}

v_array
__v_os_args (void)
{
  v_array a = string_array ();
  for (int i = 0; i < __v_argc; i++)
    push_string (&a, vstr (__v_argv[i]));
  return a;
}

v_string
__v_os_getenv (v_string key, bool *found)
{
  const char *v = getenv (cstr (key));
  *found = v != NULL;
  return v ? vstr (v) : V_LIT ("");
}

v_int
__v_os_setenv (v_string name, v_string value, int overwrite)
{
  return setenv (cstr (name), cstr (value), overwrite);
}

v_int
__v_os_unsetenv (v_string name)
{
  return unsetenv (cstr (name));
}

v_array
__v_os_environ (void)
{
  v_array a = string_array ();
  for (char **e = environ; e && *e; e++)
    push_string (&a, vstr (*e));
  return a;
}

v_int
__v_os_errno (void)
{
  return errno;
}

v_string
__v_os_strerror (int err)
{
  return vstr (strerror (err));
}

/* Returns 0 and the file type (S_IFMT bits), size and modification time,
   or -1.  */
v_int
__v_os_stat (v_string path, int follow, v_int *type, int64_t *size,
	     int64_t *mtime, v_int *mode)
{
  struct stat st;
  int r = follow ? stat (cstr (path), &st) : lstat (cstr (path), &st);
  if (r != 0)
    return -1;
  *type = (int) (st.st_mode & S_IFMT);
  *size = (int64_t) st.st_size;
  *mtime = (int64_t) st.st_mtime;
  *mode = (int) (st.st_mode & 07777);
  return 0;
}

v_int
__v_os_s_ifdir (void)
{
  return S_IFDIR;
}

v_int
__v_os_s_ifreg (void)
{
  return S_IFREG;
}

v_int
__v_os_s_iflnk (void)
{
  return S_IFLNK;
}

v_int
__v_os_access (v_string path, int mode)
{
  int m = 0;
  if (mode & 1)
    m |= X_OK;
  if (mode & 2)
    m |= W_OK;
  if (mode & 4)
    m |= R_OK;
  return access (cstr (path), m == 0 ? F_OK : m);
}

/* Open flags, from V's os module: 1 read, 2 write, 4 append, 8 create,
   16 truncate, 32 exclusive.  Returns the descriptor or -1.  */
v_int
__v_os_open (v_string path, int vflags, int perm)
{
  int flags = 0;
  if ((vflags & 3) == 3)
    flags = O_RDWR;
  else if (vflags & 2)
    flags = O_WRONLY;
  else
    flags = O_RDONLY;
  if (vflags & 4)
    flags |= O_APPEND;
  if (vflags & 8)
    flags |= O_CREAT;
  if (vflags & 16)
    flags |= O_TRUNC;
  if (vflags & 32)
    flags |= O_EXCL;
#ifdef O_CLOEXEC
  flags |= O_CLOEXEC;
#endif
  int fd;
  do
    fd = open (cstr (path), flags, perm);
  while (fd < 0 && errno == EINTR);
  return fd;
}

int64_t
__v_os_read (int fd, void *buf, int64_t n)
{
  ssize_t r;
  do
    r = read (fd, buf, (size_t) n);
  while (r < 0 && errno == EINTR);
  return r;
}

int64_t
__v_os_write (int fd, const void *buf, int64_t n)
{
  int64_t done = 0;
  while (done < n)
    {
      ssize_t r = write (fd, (const char *) buf + done, (size_t) (n - done));
      if (r < 0)
	{
	  if (errno == EINTR)
	    continue;
	  return done ? done : -1;
	}
      done += r;
    }
  return done;
}

v_int
__v_os_close (int fd)
{
  return close (fd);
}

int64_t
__v_os_lseek (int fd, int64_t offset, int whence)
{
  return (int64_t) lseek (fd, (off_t) offset,
			  whence == 0 ? SEEK_SET : whence == 1 ? SEEK_CUR
			  : SEEK_END);
}

v_int
__v_os_fsync (int fd)
{
  return fsync (fd);
}

v_int
__v_os_unlink (v_string path)
{
  return unlink (cstr (path));
}

v_int
__v_os_rmdir (v_string path)
{
  return rmdir (cstr (path));
}

v_int
__v_os_mkdir (v_string path, int mode)
{
  return mkdir (cstr (path), (mode_t) mode);
}

v_int
__v_os_rename (v_string from, v_string to)
{
  return rename (cstr (from), cstr (to));
}

v_int
__v_os_chdir (v_string path)
{
  return chdir (cstr (path));
}

v_int
__v_os_chmod (v_string path, int mode)
{
  return chmod (cstr (path), (mode_t) mode);
}

v_int
__v_os_symlink (v_string target, v_string name)
{
  return symlink (cstr (target), cstr (name));
}

v_int
__v_os_link (v_string target, v_string name)
{
  return link (cstr (target), cstr (name));
}

v_string
__v_os_readlink (v_string path, v_int *err)
{
  char buf[PATH_MAX];
  ssize_t n = readlink (cstr (path), buf, sizeof buf - 1);
  if (n < 0)
    {
      *err = errno;
      return V_LIT ("");
    }
  *err = 0;
  return __v_string_from_bytes (buf, n);
}

v_string
__v_os_getcwd (void)
{
  char buf[PATH_MAX];
  if (!getcwd (buf, sizeof buf))
    return V_LIT ("");
  return vstr (buf);
}

v_string
__v_os_realpath (v_string path)
{
  char buf[PATH_MAX];
  if (!realpath (cstr (path), buf))
    return path;
  return vstr (buf);
}

v_string
__v_os_executable (void)
{
  char buf[PATH_MAX];
#ifdef __linux__
  ssize_t n = readlink ("/proc/self/exe", buf, sizeof buf - 1);
  if (n > 0)
    return __v_string_from_bytes (buf, n);
#endif
  if (__v_argc > 0 && realpath (__v_argv[0], buf))
    return vstr (buf);
  return __v_argc > 0 ? vstr (__v_argv[0]) : V_LIT ("");
}

/* The names in directory PATH, without . and .., or errno in *ERR.  */
v_array
__v_os_listdir (v_string path, v_int *err)
{
  v_array a = string_array ();
  DIR *d = opendir (cstr (path));
  if (!d)
    {
      *err = errno;
      return a;
    }
  *err = 0;
  struct dirent *e;
  while ((e = readdir (d)) != NULL)
    {
      if (strcmp (e->d_name, ".") == 0 || strcmp (e->d_name, "..") == 0)
	continue;
      push_string (&a, vstr (e->d_name));
    }
  closedir (d);
  return a;
}

uint64_t
__v_getpid (void)
{
  return (uint64_t) getpid ();
}

uint64_t
__v_gettid (void)
{
  return (uint64_t) syscall (SYS_gettid);
}

const char *
__v_strerror (int errnum)
{
  return strerror (errnum);
}

v_int
__v_os_getpid (void)
{
  return (int) getpid ();
}

v_int
__v_os_getppid (void)
{
  return (int) getppid ();
}

v_int
__v_os_getuid (void)
{
  return (int) getuid ();
}

v_int
__v_os_geteuid (void)
{
  return (int) geteuid ();
}

v_int
__v_os_isatty (int fd)
{
  return isatty (fd);
}

v_string
__v_os_hostname (void)
{
  char buf[256];
  if (gethostname (buf, sizeof buf) != 0)
    return V_LIT ("");
  buf[sizeof buf - 1] = 0;
  return vstr (buf);
}

/* Runs CMD with the shell; returns the wait status decoded as an exit
   code, or -1.  */
v_int
__v_os_system (v_string cmd)
{
  int r = system (cstr (cmd));
  if (r == -1)
    return -1;
  if (WIFEXITED (r))
    return WEXITSTATUS (r);
  return 128 + (WIFSIGNALED (r) ? WTERMSIG (r) : 0);
}

/* Runs CMD with the shell and returns its standard output (and error, if
   the command redirects it), and its exit code in *CODE.  */
v_string
__v_os_execute (v_string cmd, v_int *code)
{
  FILE *f = popen (cstr (cmd), "r");
  if (!f)
    {
      *code = -1;
      return vstr (strerror (errno));
    }
  size_t cap = 4096, len = 0;
  char *buf = (char *) __v_alloc_noscan (cap);
  for (;;)
    {
      if (len == cap)
	{
	  buf = (char *) __v_realloc (buf, cap, cap * 2);
	  cap *= 2;
	}
      size_t n = fread (buf + len, 1, cap - len, f);
      if (n == 0)
	break;
      len += n;
    }
  int r = pclose (f);
  if (r == -1)
    *code = -1;
  else if (WIFEXITED (r))
    *code = WEXITSTATUS (r);
  else
    *code = 128 + (WIFSIGNALED (r) ? WTERMSIG (r) : 0);
  return __v_string_from_bytes (buf, (v_int) len);
}

void
__v_os_exit (int code)
{
  exit (code);
}
