// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the
// GPL version 3 with the GCC Runtime Library Exception.
module builtin

// Functions of the C library that every module can call without declaring
// them itself, as the builtin module of the official V compiler declares
// them, with the same signatures.  A module's own declaration of one of
// them takes precedence in that module.

fn C.memcpy(dest voidptr, const_src voidptr, n uint) voidptr
fn C.memcmp(const_s1 voidptr, const_s2 voidptr, n uint) i32
fn C.memmove(dest voidptr, const_src voidptr, n uint) voidptr
fn C.memset(str voidptr, c i32, n uint) voidptr
fn C.memchr(str voidptr, c i32, n uint) voidptr
fn C.calloc(uint, uint) voidptr
fn C.malloc(uint) voidptr
fn C.realloc(a voidptr, b uint) voidptr
fn C.free(ptr voidptr)
fn C.exit(code i32)
fn C.abort()
fn C.atoi(&char) i32
fn C.strlen(const_s &char) uint
fn C.strcmp(const_s1 &char, const_s2 &char) i32
fn C.strncmp(s &char, s2 &char, n uint) i32
fn C.strchr(s &char, c i32) &char
fn C.strrchr(s &char, c i32) &char
fn C.strstr(const_haystack &char, const_needle &char) &char
fn C.strerror(i32) &char
fn C.printf(const_format &char, opt ...voidptr) i32
fn C.sprintf(str &char, const_format &char, opt ...voidptr) i32
fn C.snprintf(str &char, size uint, const_format &char, opt ...voidptr) i32
fn C.sscanf(str &char, const_format &char, opt ...voidptr) i32
fn C.puts(const_msg &char) i32
fn C.getchar() i32
fn C.putchar(i32) i32
fn C.rand() i32
fn C.srand(seed u32)
fn C.isdigit(c i32) bool
fn C.isspace(c i32) i32
fn C.tolower(c i32) i32
fn C.toupper(c i32) i32
fn C.getenv(const_name &char) &char
fn C.system(cmd &char) i32

// What `long` and pointers converted to integers are in the functions
// below, the streams of stdio.h, and the directories of dirent.h.
pub type C.ptrdiff_t = int

pub type C.intptr_t = voidptr

pub type C.qsort_callback_func = fn (const_a voidptr, const_b voidptr) i32

@[typedef]
pub struct C.FILE {}

@[typedef]
pub struct C.DIR {}

// Memory.
fn C.memmem(haystack voidptr, haystacklen uint, needle voidptr, needlelen uint) voidptr
fn C.aligned_alloc(alignment uint, size uint) voidptr
fn C.posix_memalign(memptr &voidptr, alignment uint, size uint) i32
fn C.mmap(addr voidptr, length uint, prot i32, flags i32, fd i32, offset C.ptrdiff_t) voidptr
fn C.munmap(addr voidptr, length uint) i32
fn C.mprotect(addr voidptr, length uint, prot i32) i32
fn C.qsort(base voidptr, items uint, item_size uint, cb C.qsort_callback_func)

// Strings and numbers.
fn C.strdup(s &char) &char
fn C.strcasecmp(s1 &char, s2 &char) i32
fn C.strncasecmp(s1 &char, s2 &char, n i32) i32
fn C.atof(str &char) f64
fn C.abs(number i32) i32
fn C.pow(x f64, y f64) f64
fn C.fabs(x f64) f64
fn C.floor(x f64) f64
fn C.ceil(x f64) f64

// Streams.
fn C.fopen(filename &char, mode &char) &C.FILE
fn C.fclose(stream &C.FILE) i32
fn C.fileno(stream &C.FILE) i32
fn C.fread(ptr voidptr, item_size uint, items uint, stream &C.FILE) uint
fn C.fwrite(const_ptr voidptr, item_size uint, items uint, stream &C.FILE) uint
fn C.fgets(str &char, n i32, stream &C.FILE) &char
fn C.fputs(msg &char, stream &C.FILE) i32
fn C.fprintf(stream &C.FILE, const_format &char, opt ...voidptr) i32
fn C.dprintf(fd i32, const_format &char, opt ...voidptr) i32
fn C.scanf(const_format &char, opt ...voidptr) i32
fn C.fflush(stream &C.FILE) i32
fn C.fseek(stream &C.FILE, offset C.ptrdiff_t, whence i32) i32
fn C.ftell(stream &C.FILE) C.ptrdiff_t
fn C.rewind(stream &C.FILE) i32
fn C.feof(stream &C.FILE) i32
fn C.ferror(stream &C.FILE) i32
fn C.setbuf(stream voidptr, buffer &char)
fn C.setvbuf(stream &C.FILE, buffer &char, mode i32, size uint) i32
fn C.popen(command &char, mode &char) voidptr
fn C.pclose(stream &C.FILE) i32

// Files and directories.
fn C.open(path &char, flags i32, mode ...int) i32
fn C.close(fd i32) i32
fn C.read(fd i32, buf voidptr, count uint) i32
fn C.write(fd i32, const_buf voidptr, count uint) C.ptrdiff_t
fn C.pipe(pipefds &i32) i32
fn C.dup2(oldfd i32, newfd i32) i32
fn C.fcntl(fd i32, cmd i32, arg ...voidptr) i32
fn C.isatty(fd i32) i32
fn C.stat(path &char, buf voidptr) i32
fn C.access(path &char, amode i32) i32
fn C.chmod(path &char, mode u32) i32
fn C.rename(old_filename &char, new_filename &char) i32
fn C.remove(filename &char) i32
fn C.mkdir(path &char, mode u32) i32
fn C.rmdir(path &char) i32
fn C.chdir(path &char) i32
fn C.getcwd(buf &char, size uint) &char
fn C.realpath(const_path &char, resolved_path &char) &char
fn C.opendir(path &char) &C.DIR
fn C.closedir(dir &C.DIR) i32

// Processes.
fn C._exit(code i32)
fn C.getpid() i32
fn C.getuid() i32
fn C.geteuid() i32
fn C.fork() i32
fn C.wait(status &int) i32
fn C.waitpid(pid i32, status &int, options i32) i32
fn C.kill(pid i32, sig i32) i32
fn C.signal(sig i32, handler voidptr) voidptr
fn C.execve(path &char, args voidptr, envs voidptr) i32
fn C.execvp(path &char, args &&char) i32
fn C.setenv(name &char, value &char, overwrite i32) i32
fn C.unsetenv(name &char) i32
fn C.sysconf(name i32) i32
fn C.sleep(seconds u32) u32
fn C.usleep(usec u32) i32
fn C.clock() i64
fn C.clock_gettime(clock_id i32, tp voidptr) i32

// Threads.
fn C.pthread_create(thread voidptr, attr voidptr, start_routine voidptr, arg voidptr) i32
fn C.pthread_join(thread voidptr, retval voidptr) i32
fn C.pthread_detach(thread voidptr) i32
fn C.pthread_self() uint
fn C.pthread_equal(t1 voidptr, t2 voidptr) i32
fn C.pthread_attr_init(attr voidptr) i32
fn C.pthread_attr_setstacksize(attr voidptr, stacksize uint) i32
fn C.pthread_attr_setdetachstate(attr voidptr, state i32) i32
fn C.pthread_attr_destroy(attr voidptr) i32
fn C.pthread_mutex_init(mutex voidptr, attr voidptr) i32
fn C.pthread_mutex_lock(mutex voidptr) i32
fn C.pthread_mutex_unlock(mutex voidptr) i32
fn C.pthread_mutex_destroy(mutex voidptr) i32
fn C.pthread_rwlock_init(lock voidptr, attr voidptr) i32
fn C.pthread_rwlock_rdlock(lock voidptr) i32
fn C.pthread_rwlock_wrlock(lock voidptr) i32
fn C.pthread_rwlock_unlock(lock voidptr) i32
fn C.pthread_cond_init(cond voidptr, attr voidptr) i32
fn C.pthread_cond_signal(cond voidptr) i32
fn C.pthread_cond_wait(cond voidptr, mutex voidptr) i32
fn C.pthread_cond_timedwait(cond voidptr, mutex voidptr, abstime voidptr) i32
fn C.pthread_cond_destroy(cond voidptr) i32
fn C.pthread_key_create(key &uint, destructor voidptr) i32
fn C.pthread_getspecific(key uint) voidptr
fn C.pthread_setspecific(key uint, value voidptr) i32
fn C.pthread_once(control voidptr, init_routine voidptr) i32
fn C.sem_init(sem voidptr, pshared i32, value u32) i32
fn C.sem_post(sem voidptr) i32
fn C.sem_wait(sem voidptr) i32
fn C.sem_trywait(sem voidptr) i32
fn C.sem_timedwait(sem voidptr, abstime voidptr) i32
fn C.sem_destroy(sem voidptr) i32
