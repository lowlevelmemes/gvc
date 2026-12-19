// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module os

// C.dirent is an entry of a directory, as the C library lays it out.
pub struct C.dirent {
	d_ino    u64
	d_off    i64
	d_reclen u16
	d_type   u8
	d_pad0   u8
	d_namlen u16
	d_pad1   u16
	d_name   [256]char
}

fn C.readdir(voidptr) &C.dirent
fn C.fdopendir(fd i32) voidptr
