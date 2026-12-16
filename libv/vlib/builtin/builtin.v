// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the
// GPL version 3 with the GCC Runtime Library Exception.
module builtin

// IError is the interface of all errors returned by result functions.
pub interface IError {
	msg() string
	code() int
}

// Error is the default implementation of IError, meant to be embedded in
// custom error types.
pub struct Error {}

pub fn (err Error) msg() string {
	return ''
}

pub fn (err Error) code() int {
	return 0
}

// MessageError is the error type created by error() and error_with_code().
pub struct MessageError {
pub:
	msg  string
	code int
}

pub fn (err MessageError) msg() string {
	return err.msg
}

pub fn (err MessageError) code() int {
	return err.code
}

// error returns an error with the message `message`.
pub fn error(message string) IError {
	return &MessageError{
		msg: message
	}
}

// error_with_code returns an error with the message `message` and `code`.
pub fn error_with_code(message string, code int) IError {
	return &MessageError{
		msg:  message
		code: code
	}
}

// ChanState is the result of try_push and try_pop on channels.
pub enum ChanState {
	success
	not_ready
	closed
}

// EmbedFileData is the value of $embed_file().
pub struct EmbedFileData {
pub:
	path    string
	len     int
	content string
}

pub fn (e EmbedFileData) to_string() string {
	return e.content
}

pub fn (e EmbedFileData) data() &u8 {
	return e.content.str
}

pub const min_i8 = i8(-128)
pub const max_i8 = i8(127)
pub const min_i16 = i16(-32768)
pub const max_i16 = i16(32767)
pub const min_i32 = i32(-2147483648)
pub const max_i32 = i32(2147483647)
pub const min_i64 = i64(-9223372036854775807 - 1)
pub const max_i64 = i64(9223372036854775807)
pub const max_int = int(~uint(0) >> 1)
pub const min_int = -max_int - 1
pub const min_u8 = u8(0)
pub const max_u8 = u8(255)
pub const min_u16 = u16(0)
pub const max_u16 = u16(65535)
pub const min_u32 = u32(0)
pub const max_u32 = u32(4294967295)
pub const min_u64 = u64(0)
pub const max_u64 = u64(18446744073709551615)

// AttributeKind is the kind of the argument of an attribute.
pub enum AttributeKind {
	plain           // @[name]
	string          // @[name: 'arg']
	number          // @[name: 123]
	bool            // @[name: true]
	comptime_define // @[if name]
}

// VAttribute describes an attribute, for compile-time reflection.
pub struct VAttribute {
pub:
	name    string
	has_arg bool
	arg     string
	kind    AttributeKind
}

fn C.__v_arguments() []string

// arguments returns the command line arguments, the program name first.
pub fn arguments() []string {
	return C.__v_arguments()
}

// SliceIndex describes one part of an index or slice expression, for
// types that overload `[]` with `SliceIndex` or `[]SliceIndex`.
pub struct SliceIndex {
pub:
	is_range bool
	value    int
	low      int
	high     int
	has_low  bool
	has_high bool
}
