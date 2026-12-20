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
#include <fcntl.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <spawn.h>
#include <poll.h>
#include <termios.h>
#include <utime.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#ifdef __linux__
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <time.h>
#endif
#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__DragonFly__) \
    || defined(__OpenBSD__) || defined(__NetBSD__)
#include <sys/sysctl.h>
#endif
#ifdef __APPLE__
#include <crt_externs.h>
#include <mach-o/dyld.h>
#endif
#if defined(__FreeBSD__) || defined(__DragonFly__)
#include <pthread_np.h>
#endif
#ifdef __FreeBSD__
#include <sys/procctl.h>
#endif
#ifdef __OpenBSD__
#include <sys/proc.h>
#endif
#ifdef __NetBSD__
#include <lwp.h>
#endif

/* The environment.  A shared library on Darwin cannot refer to environ,
   which only programs have.  */
#ifdef __APPLE__
#define v_environ (*_NSGetEnviron ())
#else
extern char **environ;
#define v_environ environ
#endif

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
  for (char **e = v_environ; e && *e; e++)
    push_string (&a, vstr (*e));
  return a;
}

v_int
__v_os_errno (void)
{
  return errno;
}

/* C.stdin, C.stdout and C.stderr: 0, 1 and 2.  */

void *
__v_c_stream (v_int n)
{
  return n == 0 ? stdin : n == 1 ? stdout : stderr;
}

/* C.errno = E.  */

void
__v_set_errno (v_int e)
{
  errno = e;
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
   16 truncate, 32 exclusive, 64 synchronous, 128 nonblocking, 256 no
   controlling terminal.  Returns the descriptor or -1.  */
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
  if (vflags & 64)
    flags |= O_SYNC;
  if (vflags & 128)
    flags |= O_NONBLOCK;
  if (vflags & 256)
    flags |= O_NOCTTY;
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

#if !defined(__linux__) && !defined(__APPLE__) && !defined(__FreeBSD__) \
    && !defined(__DragonFly__) && !defined(__NetBSD__)
/* Without a way to ask the kernel for the executable, it is found from
   argv[0], which may be relative to the directory the program started
   in.  */
static char start_dir[PATH_MAX];

static void __attribute__ ((constructor))
record_start_dir (void)
{
  if (!getcwd (start_dir, sizeof start_dir))
    start_dir[0] = 0;
}
#define V_EXE_FROM_ARGV0 1
#endif

/* Writes the absolute path of the executable to BUF, of PATH_MAX bytes,
   and returns its length, or -1 when it is unknown.  */
v_int
__v_exe_path (char *buf)
{
#if defined(__linux__)
  ssize_t n = readlink ("/proc/self/exe", buf, PATH_MAX - 1);
  if (n > 0)
    {
      buf[n] = 0;
      return n;
    }
#elif defined(__APPLE__)
  char tmp[PATH_MAX];
  uint32_t size = sizeof tmp;
  if (_NSGetExecutablePath (tmp, &size) == 0 && realpath (tmp, buf))
    return (v_int) strlen (buf);
#elif defined(__FreeBSD__) || defined(__DragonFly__) || defined(__NetBSD__)
#ifdef __NetBSD__
  int mib[4] = { CTL_KERN, KERN_PROC_ARGS, -1, KERN_PROC_PATHNAME };
#else
  int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1 };
#endif
  size_t len = PATH_MAX;
  if (sysctl (mib, 4, buf, &len, NULL, 0) == 0 && len > 1 && buf[0] == '/')
    return (v_int) strlen (buf);
#endif
  if (__v_argc < 1 || !__v_argv[0] || !__v_argv[0][0])
    return -1;
  const char *a0 = __v_argv[0];
  char cand[PATH_MAX];
  if (strchr (a0, '/'))
    {
#ifdef V_EXE_FROM_ARGV0
      if (a0[0] != '/' && start_dir[0])
	{
	  snprintf (cand, sizeof cand, "%s/%s", start_dir, a0);
	  a0 = cand;
	}
#endif
      return realpath (a0, buf) ? (v_int) strlen (buf) : -1;
    }
  /* A name that the shell found in PATH.  */
  const char *path = getenv ("PATH");
  if (!path)
    path = "/usr/bin:/bin";
  while (*path)
    {
      size_t dl = strcspn (path, ":");
      if (dl == 0)
	snprintf (cand, sizeof cand, "%s", a0);
      else
	snprintf (cand, sizeof cand, "%.*s/%s", (int) dl, path, a0);
      if (access (cand, X_OK) == 0 && realpath (cand, buf))
	return (v_int) strlen (buf);
      path += dl;
      if (*path == ':')
	path++;
    }
  return -1;
}

v_string
__v_os_executable (void)
{
  char buf[PATH_MAX];
  v_int n = __v_exe_path (buf);
  if (n > 0)
    return __v_string_from_bytes (buf, n);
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

/* The id that the system gives the calling thread.  */
uint64_t
__v_gettid (void)
{
#if defined(__linux__)
  return (uint64_t) syscall (SYS_gettid);
#elif defined(__APPLE__)
  uint64_t tid = 0;
  pthread_threadid_np (NULL, &tid);
  return tid;
#elif defined(__FreeBSD__)
  return (uint64_t) pthread_getthreadid_np ();
#elif defined(__DragonFly__)
  return (uint64_t) lwp_gettid ();
#elif defined(__OpenBSD__)
  return (uint64_t) getthrid ();
#elif defined(__NetBSD__)
  return (uint64_t) _lwp_self ();
#else
  return (uint64_t) (uintptr_t) pthread_self ();
#endif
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

/* Runs CMD with the shell; returns its exit code, or 128 and the number
   of the signal that killed it, which *SIG also gets, or -1.  */
v_int
__v_os_system (v_string cmd, v_int *sig)
{
  *sig = 0;
  int r = system (cstr (cmd));
  if (r == -1)
    return -1;
  if (WIFEXITED (r))
    return WEXITSTATUS (r);
  if (WIFSIGNALED (r))
    {
      *sig = WTERMSIG (r);
      return 128 + *sig;
    }
  return 0;
}

void
__v_os_exit (int code)
{
  exit (code);
}

/* The whole file PATH, for the time zone data of the time module; OK says
   whether it could be read.  */

v_array
__v_read_file_bytes (v_string path, bool *ok)
{
  v_array a = __v_array_new (0, 0, 1, 1);
  *ok = false;
  FILE *f = fopen (cstr (path), "rb");
  if (!f)
    return a;
  char buf[4096];
  size_t n;
  while ((n = fread (buf, 1, sizeof buf, f)) > 0)
    __v_array_push_many (&a, buf, (v_int) n, 1);
  fclose (f);
  *ok = true;
  return a;
}

/* Time.strftime of the time module: the UTC time UNIX_SECONDS in the
   format FMT of C's strftime.  */

v_string
__v_strftime (v_string fmt, int64_t unix_seconds)
{
  time_t t = (time_t) unix_seconds;
  struct tm tm;
  char buf[1024];
  /* Not for a year that an int does not hold.  */
  if ((int64_t) t != unix_seconds || !gmtime_r (&t, &tm))
    return V_LIT ("");
  size_t n = strftime (buf, sizeof buf, cstr (fmt), &tm);
  return __v_string_from_bytes (buf, (v_int) n);
}

/* at_exit() of the builtin module: FN runs at exit, as C's atexit has
   it.  */

int
__v_at_exit (void (*fn) (void))
{
  return atexit (fn);
}

/* ------------------------------------------------------------------
   More of the os module: what needs the structures of the system, or
   must not allocate between a fork and an exec.  */

/* A NULL terminated vector of C copies of the strings of A, after FIRST
   if it is not NULL: made before a fork, as the child must not
   allocate.  */

static char **
cstr_vector (const char *first, v_array a)
{
  v_int n = a.len + (first ? 1 : 0), k = 0;
  char **v = (char **) __v_alloc ((n + 1) * sizeof (char *));
  if (first)
    v[k++] = (char *) first;
  for (v_int i = 0; i < a.len; i++)
    v[k++] = cstr (((v_string *) a.data)[i]);
  v[k] = 0;
  return v;
}

static void
fill_stat (const struct stat *st, int64_t *f)
{
  f[0] = (int64_t) st->st_dev;
  f[1] = (int64_t) st->st_ino;
  f[2] = (int64_t) st->st_mode;
  f[3] = (int64_t) st->st_nlink;
  f[4] = (int64_t) st->st_uid;
  f[5] = (int64_t) st->st_gid;
  f[6] = (int64_t) st->st_rdev;
  f[7] = (int64_t) st->st_size;
  f[8] = (int64_t) st->st_atime;
  f[9] = (int64_t) st->st_mtime;
  f[10] = (int64_t) st->st_ctime;
}

/* Fills F with the fields of os.Stat, in its order: dev, inode, mode,
   nlink, uid, gid, rdev, size, atime, mtime and ctime.  Returns 0, or -1
   with errno set.  */
v_int
__v_os_stat_full (v_string path, int follow, int64_t *f)
{
  struct stat st;
  const char *p = cstr (path);
  if ((follow ? stat (p, &st) : lstat (p, &st)) != 0)
    return -1;
  fill_stat (&st, f);
  return 0;
}

v_int
__v_os_fstat_full (int fd, int64_t *f)
{
  struct stat st;
  if (fstat (fd, &st) != 0)
    return -1;
  fill_stat (&st, f);
  return 0;
}

/* Fills OUT with sysname, nodename, release, version and machine.  */
v_int
__v_os_uname (v_string *out)
{
  struct utsname u;
  if (uname (&u) < 0)
    return -1;
  out[0] = vstr (u.sysname);
  out[1] = vstr (u.nodename);
  out[2] = vstr (u.release);
  out[3] = vstr (u.version);
  out[4] = vstr (u.machine);
  return 0;
}

v_int
__v_os_utime (v_string path, int64_t actime, int64_t modtime)
{
  struct utimbuf u;
  u.actime = (time_t) actime;
  u.modtime = (time_t) modtime;
  return utime (cstr (path), &u);
}

/* Fills OUT with the total, available and used bytes of the file system
   of PATH.  */
v_int
__v_os_disk_usage (v_string path, uint64_t *out)
{
  struct statvfs vfs;
  if (statvfs (cstr (path), &vfs) == -1)
    return -1;
  uint64_t unit = vfs.f_frsize ? (uint64_t) vfs.f_frsize
			       : (uint64_t) vfs.f_bsize;
  out[0] = unit * (uint64_t) vfs.f_blocks;
  out[1] = unit * (uint64_t) vfs.f_bavail;
  out[2] = unit * ((uint64_t) vfs.f_blocks - (uint64_t) vfs.f_bfree);
  return 0;
}

v_int
__v_os_truncate (v_string path, uint64_t len)
{
  int fd = open (cstr (path), O_WRONLY | O_CLOEXEC);
  if (fd < 0)
    return -1;
  int r = ftruncate (fd, (off_t) len);
  int e = errno;
  close (fd);
  errno = e;
  return r;
}

v_int
__v_os_chown (v_string path, int owner, int group)
{
  return chown (cstr (path), (uid_t) owner, (gid_t) group);
}

v_int
__v_os_getgid (void)
{
  return (int) getgid ();
}

v_int
__v_os_getegid (void)
{
  return (int) getegid ();
}

v_int
__v_os_page_size (void)
{
  return (int) sysconf (_SC_PAGESIZE);
}

v_string
__v_os_getlogin (v_int *ok)
{
  const char *s = getlogin ();
  *ok = s != 0;
  return vstr (s ? s : "");
}

/* Creates and removes a file in FOLDER, to see whether it is
   writable.  */
v_int
__v_os_try_temp_file (v_string folder)
{
  v_string sep = { (uint8_t *) "/XXXXXX", 7, 1 };
  char *p = cstr (__v_string_concat (folder, sep));
  int fd = mkstemp (p);
  if (fd == -1)
    return -1;
  close (fd);
  unlink (p);
  return 0;
}

v_int
__v_os_mkfifo (v_string path, uint32_t mode)
{
  return mkfifo (cstr (path), (mode_t) mode);
}

v_int
__v_os_is_fifo_mode (int64_t mode)
{
  return S_ISFIFO ((mode_t) mode);
}

/* Whether a read from FD would not wait.  */
v_int
__v_os_fd_pending (int fd)
{
  int avail = 0;
  if (ioctl (fd, FIONREAD, &avail) == 0)
    return avail > 0;
  struct pollfd p = { fd, POLLIN, 0 };
  if (poll (&p, 1, 0) <= 0 || (p.revents & POLLNVAL))
    return 0;
  return (p.revents & (POLLIN | POLLHUP | POLLERR)) != 0;
}

v_int
__v_os_dup (int fd)
{
  return dup (fd);
}

v_int
__v_os_dup2 (int fd1, int fd2)
{
  return dup2 (fd1, fd2);
}

v_int
__v_os_pipe (int *fds)
{
  return pipe (fds);
}

static int
pipe_cloexec (int *fds)
{
#if defined(O_CLOEXEC) \
    && (defined(__linux__) || defined(__FreeBSD__) || defined(__OpenBSD__) \
	|| defined(__NetBSD__) || defined(__DragonFly__))
  return pipe2 (fds, O_CLOEXEC);
#else
  if (pipe (fds) != 0)
    return -1;
  fcntl (fds[0], F_SETFD, FD_CLOEXEC);
  fcntl (fds[1], F_SETFD, FD_CLOEXEC);
  return 0;
#endif
}

#if defined(__OpenBSD__)
/* Runs AV with a search of PATH, with its standard output and error going
   to OUT.  Returns 0 and the pid of the child, or an error number.  This
   stands in for posix_spawnp, which tells that a program could not be run
   only by the exit code 127 here, as POSIX lets it: the child writes the
   reason to a pipe that a successful exec closes.  */
static int
spawn_to_fd (char **av, int out, pid_t *child)
{
  int report[2];
  if (pipe_cloexec (report) != 0)
    return errno;
  pid_t pid = fork ();
  if (pid == 0)
    {
      if (dup2 (out, STDOUT_FILENO) != -1 && dup2 (out, STDERR_FILENO) != -1)
	execvp (av[0], av);
      int why = errno;
      while (write (report[1], &why, sizeof why) < 0 && errno == EINTR)
	;
      _exit (127);
    }
  int err = pid < 0 ? errno : 0;
  close (report[1]);
  if (pid > 0)
    {
      ssize_t n;
      do
	n = read (report[0], &err, sizeof err);
      while (n < 0 && errno == EINTR);
      if (n != (ssize_t) sizeof err)
	err = 0;
      else
	while (waitpid (pid, 0, 0) < 0 && errno == EINTR)
	  ;
    }
  close (report[0]);
  *child = pid;
  return err;
}
#endif

/* Starts `sh -c CMD' if SHELL, and else ARGV with a search of PATH, with
   its standard output and error going to a pipe.  Returns 0, the pid of
   the child and the read end of the pipe, or -1.  */
v_int
__v_os_capture_start (v_array argv, v_string cmd, int shell, int *pid,
		      int *fd)
{
  char **av;
  if (shell)
    {
      av = (char **) __v_alloc (4 * sizeof (char *));
      av[0] = (char *) "/bin/sh";
      av[1] = (char *) "-c";
      av[2] = cstr (cmd);
      av[3] = 0;
    }
  else
    {
      if (argv.len == 0)
	return -1;
      av = cstr_vector (0, argv);
    }
  int p[2];
  if (pipe_cloexec (p) != 0)
    return -1;
#if defined(__OpenBSD__)
  pid_t child = 0;
  int err = spawn_to_fd (av, p[1], &child);
#else
  posix_spawn_file_actions_t fa;
  if (posix_spawn_file_actions_init (&fa) != 0)
    {
      close (p[0]);
      close (p[1]);
      return -1;
    }
  int err = posix_spawn_file_actions_adddup2 (&fa, p[1], STDOUT_FILENO);
  if (!err)
    err = posix_spawn_file_actions_adddup2 (&fa, p[1], STDERR_FILENO);
  pid_t child = 0;
  if (!err)
    err = shell ? posix_spawn (&child, "/bin/sh", &fa, 0, av, v_environ)
		: posix_spawnp (&child, av[0], &fa, 0, av, v_environ);
  posix_spawn_file_actions_destroy (&fa);
#endif
  close (p[1]);
  if (err)
    {
      close (p[0]);
      return -1;
    }
  *pid = (int) child;
  *fd = p[0];
  return 0;
}

/* Waits for the child PID; MODE is 0 to wait, 1 not to wait (WNOHANG)
   and 2 to report stopped children too (WUNTRACED).  Returns what waitpid
   returns, and when that is the pid, the way the child ended in *KIND (0
   exited, 1 killed by a signal, 2 stopped) and its exit code or signal in
   *VALUE.  */
v_int
__v_os_wait_child (int pid, int mode, int *kind, int *value)
{
  int status = 0, r;
  int options = mode == 1 ? WNOHANG : mode == 2 ? WUNTRACED : 0;
  do
    r = waitpid ((pid_t) pid, &status, options);
  while (r < 0 && errno == EINTR);
  if (r <= 0)
    return r;
  if (WIFSTOPPED (status))
    {
      *kind = 2;
      *value = WSTOPSIG (status);
    }
  else if (WIFSIGNALED (status))
    {
      *kind = 1;
      *value = WTERMSIG (status);
    }
  else
    {
      *kind = 0;
      *value = WEXITSTATUS (status);
    }
  return r;
}

/* Sends to PID (to its process group if GROUP): WHICH is 0 for SIGKILL,
   1 for SIGTERM, 2 for SIGSTOP and 3 for SIGCONT.  */
v_int
__v_os_signal_process (int pid, int which, int group)
{
  static const int sigs[] = { SIGKILL, SIGTERM, SIGSTOP, SIGCONT };
  return kill (group ? -(pid_t) pid : (pid_t) pid, sigs[which & 3]);
}

/* Writes S and a decimal CODE to the standard error of a child that
   failed to start, without allocating.  */
static void
child_report (const char *s, v_int len, int code, bool with_code)
{
  if (len > 0 && write (2, s, (size_t) len) < 0)
    return;
  if (!with_code)
    return;
  char buf[32] = "; code: ";
  int n = 8;
  char digits[16];
  int d = 0;
  unsigned u = code > 0 ? (unsigned) code : 0;
  do
    digits[d++] = (char) ('0' + u % 10);
  while ((u /= 10) != 0);
  while (d > 0)
    buf[n++] = digits[--d];
  buf[n++] = '\n';
  if (write (2, buf, (size_t) n) < 0)
    return;
}

/* Starts a process for os.Process: EXE, already resolved, with the
   arguments ARGV (EXE's name not included) and the environment ENV.
   FLAGS: 1 a new process group, 2 a new session, 4 standard input,
   output and error through pipes, 8 standard error into the pipe of
   standard output, 16 stopped before it runs EXE, 32 standard input from
   the file STDIN_PATH.  FDS receives the parent's ends of the pipes, or
   -1.  WORK_DIR, when not empty, is the child's working folder.  The
   child writes RESOLVE_ERROR, when it is not empty, or the reasons it
   could not open STDIN_PATH (STDIN_ERROR) or run EXE (EXEC_ERROR), to its
   standard error, and exits with 1.  Returns the pid, or -1.  */
v_int
__v_os_spawn (v_string exe, v_array argv, v_array env, v_string work_dir,
	      v_string stdin_path, v_string resolve_error,
	      v_string stdin_error, v_string exec_error, int flags, int *fds)
{
  char *cexe = cstr (exe);
  char **av = cstr_vector (cexe, argv);
  char **ev = cstr_vector (0, env);
  char *cwork = work_dir.len ? cstr (work_dir) : 0;
  char *cstdin = (flags & 32) ? cstr (stdin_path) : 0;
  bool redirect = flags & 4, merge = flags & 8;
  int in[2] = { -1, -1 }, out[2] = { -1, -1 }, err[2] = { -1, -1 };
  fds[0] = fds[1] = fds[2] = -1;
  if (redirect)
    {
      if (!cstdin && pipe_cloexec (in) != 0)
	return -1;
      if (pipe_cloexec (out) != 0)
	return -1;
      if (!merge && pipe_cloexec (err) != 0)
	return -1;
    }
  pid_t pid = fork ();
  if (pid != 0)
    {
      if (redirect)
	{
	  if (!cstdin)
	    {
	      fds[0] = in[1];
	      close (in[0]);
	    }
	  fds[1] = out[0];
	  close (out[1]);
	  if (!merge)
	    {
	      fds[2] = err[0];
	      close (err[1]);
	    }
	}
      return (int) pid;
    }
  if (flags & 2)
    setsid ();
  else if (flags & 1)
    setpgid (0, 0);
  if (flags & 16)
    kill (getpid (), SIGSTOP);
  int stdin_fd = -1;
  if (cstdin)
    {
      stdin_fd = open (cstdin, O_RDONLY);
      if (stdin_fd == -1)
	{
	  child_report ((const char *) stdin_error.str, stdin_error.len,
			errno, true);
	  _exit (1);
	}
    }
  if (redirect)
    {
      dup2 (cstdin ? stdin_fd : in[0], 0);
      dup2 (out[1], 1);
      dup2 (merge ? out[1] : err[1], 2);
    }
  else if (cstdin)
    dup2 (stdin_fd, 0);
  if (stdin_fd > 2)
    close (stdin_fd);
  if (resolve_error.len)
    {
      child_report ((const char *) resolve_error.str, resolve_error.len,
		    0, false);
      _exit (1);
    }
  if (cwork && chdir (cwork) != 0)
    {
      /* Like the official os module, try to run EXE anyway.  */
    }
  execve (cexe, av, ev);
  child_report ((const char *) exec_error.str, exec_error.len, errno, true);
  _exit (1);
}

v_int
__v_os_execvp (v_string path, v_array args)
{
  char *p = cstr (path);
  return execvp (p, cstr_vector (p, args));
}

v_int
__v_os_execve (v_string path, v_array args, v_array env)
{
  char *p = cstr (path);
  return execve (p, cstr_vector (p, args), cstr_vector (0, env));
}

v_int
__v_os_fork (void)
{
  return (int) fork ();
}

v_int
__v_os_wait (void)
{
  return (int) wait (0);
}

v_int
__v_os_wait4 (int pid, v_int *status, int options, void *rusage)
{
  int st = 0;
  int r = (int) wait4 ((pid_t) pid, status ? &st : 0, options,
		       (struct rusage *) rusage);
  if (r > 0 && status)
    *status = st;
  return r;
}

/* Maps PATH: LEN bytes of a file it creates, if CREATE, and else the whole
   file.  Returns the address and the size in *SIZE, or NULL with *ERR 1
   for errors with errno, 2 when the size of the file is unknown and 3 for
   empty files.  */
void *
__v_os_mmap (v_string path, uint64_t len, int write, int create,
	     uint64_t *size, v_int *err)
{
  int flags = (write ? O_RDWR : O_RDONLY) | O_CLOEXEC;
  if (create)
    flags |= O_CREAT | O_TRUNC;
  int fd = open (cstr (path), flags, 0644);
  *err = 1;
  if (fd == -1)
    return 0;
  uint64_t n = len;
  void *addr = 0;
  if (create)
    {
      if (ftruncate (fd, (off_t) n) != 0)
	goto fail;
    }
  else
    {
      struct stat st;
      if (fstat (fd, &st) != 0)
	{
	  *err = 2;
	  goto fail;
	}
      n = (uint64_t) st.st_size;
      if (n == 0)
	{
	  *err = 3;
	  goto fail;
	}
    }
  addr = mmap (0, (size_t) n, write ? PROT_READ | PROT_WRITE : PROT_READ,
	       MAP_SHARED, fd, 0);
  if (addr == MAP_FAILED)
    {
      addr = 0;
      goto fail;
    }
  close (fd);
  *size = n;
  *err = 0;
  return addr;
 fail:;
  int e = errno;
  close (fd);
  errno = e;
  return 0;
}

v_int
__v_os_munmap (void *addr, uint64_t len)
{
  return munmap (addr, (size_t) len);
}

v_int
__v_os_msync (void *addr, uint64_t len)
{
  return msync (addr, (size_t) len, MS_SYNC);
}

/* Signal handlers: a C handler calls the V handler of each signal.  */

static void *signal_handlers[65];

void
__v_run_signal_handler (int sig)
{
  void (*h) (v_int) = (void (*) (v_int)) signal_handlers[sig];
  if (h && (void *) h != (void *) SIG_DFL && (void *) h != (void *) SIG_IGN)
    h ((v_int) sig);
}

static void
signal_trampoline (int sig)
{
  /* One that the thread itself causes would come again and again.  */
  bool fault = sig == SIGSEGV || sig == SIGBUS || sig == SIGFPE
	       || sig == SIGILL || sig == SIGTRAP || sig == SIGABRT;
  if (fault || !__v_glue_signal_later (sig))
    __v_run_signal_handler (sig);
}

#if defined(__linux__)
/* The handlers of the collector for the signals that it stops threads
   with, when the program handles one of them too.  */
static struct sigaction collector_actions[65];

/* Whether the collector has stopped the thread, and the signal for the
   program that came meanwhile.  */
static __thread volatile sig_atomic_t stopped, deferred;

/* Does what the program wants on SIG, which it shares with the collector:
   calls its handler, or stands in for SIG_IGN or SIG_DFL.  */
static void
handle_shared_signal (int sig)
{
  void *h = signal_handlers[sig];
  if (h == (void *) SIG_IGN)
    return;
  if (h == (void *) SIG_DFL)
    {
      signal (sig, SIG_DFL);
      raise (sig);
      return;
    }
  signal_trampoline (sig);
}

/* Handles a signal that the collector uses.  The collector gets those that
   threads of the program send, which are its own: one from outside would
   stop the thread for good.  The program gets the others, once its thread
   runs, and its handler does not block the signal, as the collector may
   have to stop the thread meanwhile.  */
static void
shared_signal_trampoline (int sig, siginfo_t *info, void *context)
{
  bool own = info->si_code == SI_TKILL && info->si_pid == getpid ();
  if (own)
    {
      const struct sigaction *a = &collector_actions[sig];
      bool stop = __v_gc_uses_signal (sig) == 1;
      if (stop)
	stopped++;
      if (a->sa_flags & SA_SIGINFO)
	a->sa_sigaction (sig, info, context);
      else
	a->sa_handler (sig);
      if (stop)
	stopped--;
    }
  if (stopped)
    {
      if (!own)
	deferred = sig;
      return;
    }
  int late = deferred;
  deferred = 0;
  if (own && !late)
    return;
  pthread_sigmask (SIG_SETMASK, &((ucontext_t *) context)->uc_sigmask, 0);
  if (late)
    handle_shared_signal (late);
  if (!own)
    handle_shared_signal (sig);
}

static void
install_shared_handlers (void)
{
  for (int sig = 1; sig < 65; sig++)
    if (__v_gc_uses_signal (sig)
	&& sigaction (sig, 0, &collector_actions[sig]) == 0)
      {
	struct sigaction a = collector_actions[sig];
	a.sa_flags |= SA_SIGINFO;
	a.sa_sigaction = shared_signal_trampoline;
	sigaction (sig, &a, 0);
      }
}
#endif

/* Whether the collector uses SIG, which then goes to both it and the
   program.  Only on Linux does it use signals that programs can name.  */
static bool
share_signal (int sig)
{
#if defined(__linux__)
  static pthread_once_t once = PTHREAD_ONCE_INIT;
  if (__v_gc_uses_signal (sig))
    {
      pthread_once (&once, install_shared_handlers);
      return true;
    }
#endif
  (void) sig;
  return false;
}

/* Stands for SIG_IGN, which is no function, where a V program gets the handler
   that a signal had.  */

static void
ignored_signal (v_int sig)
{
  (void) sig;
}

/* Makes the V function H, or the system's SIG_DFL or SIG_IGN, the handler of
   SIG.  Returns the previous V handler, or the previous C handler if there
   was none, or null for SIG_DFL, and sets *ERR on errors.  */
void *
__v_os_signal (int sig, void *h, v_int *err)
{
  *err = 0;
  if (h == (void *) ignored_signal)
    h = (void *) SIG_IGN;
  if (sig <= 0 || sig >= 65)
    {
      *err = EINVAL;
      return 0;
    }
  void *prev_v = signal_handlers[sig];
  bool plain = h == (void *) SIG_DFL || h == (void *) SIG_IGN;
  if (!plain || __v_gc_uses_signal (sig))
    signal_handlers[sig] = h;
  if (share_signal (sig))
    return prev_v == (void *) SIG_IGN ? (void *) ignored_signal : prev_v;
  void (*prev) (int)
    = signal (sig, plain ? (void (*) (int)) h : signal_trampoline);
  if (prev == SIG_ERR)
    {
      signal_handlers[sig] = prev_v;
      *err = EINVAL;
      return 0;
    }
  return prev == signal_trampoline ? prev_v
	 : prev == SIG_IGN ? (void *) ignored_signal : (void *) prev;
}

/* Blocks the N signals SIGS in the calling thread, but for those that the
   collector uses, which go to the program's handlers, if it has any.  */
void
__v_os_block_signals (const v_int *sigs, v_int n)
{
  sigset_t set;
  sigemptyset (&set);
  for (v_int i = 0; i < n; i++)
    if (!share_signal ((int) sigs[i]))
      sigaddset (&set, (int) sigs[i]);
  pthread_sigmask (SIG_BLOCK, &set, 0);
}

/* Turns the echo of the terminal FD on or off.  */
v_int
__v_os_set_echo (int fd, int on)
{
  struct termios t;
  if (tcgetattr (fd, &t) != 0)
    return -1;
  if (on)
    t.c_lflag |= ECHO;
  else
    t.c_lflag &= ~(tcflag_t) ECHO;
  return tcsetattr (fd, TCSANOW, &t);
}

/* Whether a debugger traces the program: on Linux, a child that cannot
   trace its parent says so, and elsewhere the kernel.  */
v_int
__v_os_debugger_present (void)
{
#if defined(__APPLE__)
  struct kinfo_proc kp;
  size_t size = sizeof kp;
  int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, (int) getpid () };
  memset (&kp, 0, sizeof kp);
  if (sysctl (mib, 4, &kp, &size, NULL, 0) != 0)
    return 0;
  return (kp.kp_proc.p_flag & P_TRACED) != 0;
#elif defined(__FreeBSD__)
  int tracer = -1;
  if (procctl (P_PID, getpid (), PROC_TRACE_STATUS, &tracer) != 0)
    return 0;
  return tracer > 0;
#elif defined(__OpenBSD__)
  struct kinfo_proc kp;
  size_t size = sizeof kp;
  int mib[6] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, (int) getpid (),
		 (int) sizeof kp, 1 };
  if (sysctl (mib, 6, &kp, &size, NULL, 0) != 0 || size == 0)
    return 0;
  return (kp.p_psflags & PS_TRACED) != 0;
#elif defined(__linux__)
  pid_t pid = fork ();
  if (pid == 0)
    {
      pid_t ppid = getppid ();
      if (ptrace (PTRACE_ATTACH, ppid, 0, 0) == 0)
	{
	  waitpid (ppid, 0, 0);
	  ptrace (PTRACE_DETACH, ppid, 0, 0);
	  _exit (0);
	}
      _exit (1);
    }
  int status = 0;
  waitpid (pid, &status, 0);
  return WEXITSTATUS (status) != 0;
#else
  return 0;
#endif
}

/* A pipe from a command, which the copies of the V value that stands for it
   share: F is null once it is closed.  */
typedef struct os_pipe
{
  FILE *f;
} os_pipe;

void *
__v_os_popen (v_string cmd)
{
  os_pipe *p = (os_pipe *) __v_alloc_noscan (sizeof *p);
  p->f = popen (cstr (cmd), "r");
  return p->f ? p : 0;
}

/* Closes the pipe P, and returns the exit code of its command, or its signal,
   or -1 if it was closed before.  */
v_int
__v_os_pclose (void *p)
{
  FILE *f = p ? __atomic_exchange_n (&((os_pipe *) p)->f, 0, __ATOMIC_ACQ_REL)
	      : 0;
  if (!f)
    return -1;
  int r = pclose (f);
  if (r == -1)
    return -1;
  if (WIFEXITED (r))
    return WEXITSTATUS (r);
  return WIFSIGNALED (r) ? WTERMSIG (r) : 0;
}

/* Reads a line from the pipe P, without its newline; at the end of P, sets
   *EOF.  */
v_string
__v_os_read_line (void *p, v_int *eof)
{
  FILE *f = p ? __atomic_load_n (&((os_pipe *) p)->f, __ATOMIC_ACQUIRE) : 0;
  if (!f)
    {
      *eof = 1;
      return V_LIT ("");
    }
  size_t cap = 256, len = 0;
  char *buf = (char *) __v_alloc_noscan (cap);
  for (;;)
    {
      int c = getc (f);
      if (c == EOF)
	{
	  *eof = 1;
	  break;
	}
      if (c == '\n')
	break;
      if (len == cap)
	{
	  buf = (char *) __v_realloc (buf, cap, cap * 2);
	  cap *= 2;
	}
      buf[len++] = (char) c;
    }
  return __v_string_from_bytes (buf, (v_int) len);
}

void *
__v_os_fopen (v_string path, v_string mode)
{
  FILE *f = fopen (cstr (path), cstr (mode));
  if (f)
    fcntl (fileno (f), F_SETFD, FD_CLOEXEC);
  return f;
}

v_int
__v_os_fileno (void *f)
{
  return fileno ((FILE *) f);
}

void
__v_os_flush (void)
{
  fflush (stdout);
}
