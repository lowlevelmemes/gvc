// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module os

// Functions of the C library that a program which imports os can call without
// declaring them itself, as the os module of the official V compiler declares
// them.  Those of structs whose layout differs between systems are left to
// the programs that need them.

struct C.rusage {}

pub struct C.timespec {
	tv_sec  i64
	tv_nsec i64
}

struct C.utimbuf {
	actime  i64
	modtime i64
}

fn C.readlink(pathname &char, buf &char, bufsiz uint) i32
fn C.symlink(&char, &char) i32
fn C.link(&char, &char) i32
fn C.mkstemp(stemplate &u8) i32
fn C.chown(&char, i32, i32) i32
fn C.ftruncate(i32, u64) i32
fn C.utime(&char, &C.utimbuf) i32
fn C.dup(fd i32) i32

fn C.fdopen(fd i32, mode &char) &C.FILE
fn C.freopen(&char, &char, &C.FILE) &C.FILE
fn C.fseeko(&C.FILE, u64, i32) i32
fn C.getc(&C.FILE) i32
fn C.getline(voidptr, voidptr, voidptr) i32

fn C.sigaction(i32, voidptr, voidptr) i32
fn C.wait4(pid i32, status &i32, options i32, rusage &C.rusage) i32
fn C.setpgid(pid i32, pgid i32) i32
fn C.setsid() i32
fn C.getppid() i32
fn C.getgid() i32
fn C.getegid() i32
fn C.getlogin() &char
fn C.gethostname(&char, uint) i32
fn C.msync(addr voidptr, len uint, flags i32) i32
fn C.nanosleep(req &C.timespec, rem &C.timespec) i32
