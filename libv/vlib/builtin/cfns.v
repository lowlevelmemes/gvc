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
