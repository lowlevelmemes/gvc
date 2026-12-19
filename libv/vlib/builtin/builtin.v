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
struct MessageError {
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

// None__ is the error that `none` stands for where an IError is expected,
// as with the official V compiler: its message is empty, and it prints as
// `none`.
struct None__ {
	Error
}

fn (_ None__) str() string {
	return 'none'
}

fn C.__v_iface_nil(p voidptr) bool

// str returns the message of the error, with its code when it is
// positive, `none` for none, or `nil` for no error at all.
pub fn (err IError) str() string {
	if C.__v_iface_nil(&err) {
		return 'nil'
	}
	if err is None__ {
		return 'none'
	}
	c := err.code()
	if c > 0 {
		return err.msg() + '; code: ' + c.str()
	}
	return err.msg()
}

// free releases the error, as the official builtin module's does, which the
// collector does here: the error and what it refers to may still be in use
// elsewhere.
@[unsafe]
pub fn (ie &IError) free() {
}

// none_ierror returns `none` as an IError.
fn none_ierror() IError {
	return &None__{}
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

// to_bytes returns the bytes of the file in an array of their own.
pub fn (e EmbedFileData) to_bytes() []u8 {
	return e.content.bytes()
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

// FieldData describes a field of a struct, as `$for f in T.fields` has it
// in `f`; typ and unaliased_typ are type indexes, as typeof(...).idx.
pub struct FieldData {
pub:
	name          string
	typ           int
	unaliased_typ int
	attrs         []string
	attributes    []VAttribute
	is_pub        bool
	is_mut        bool
	is_embed      bool
	is_shared     bool
	is_atomic     bool
	is_option     bool
	is_array      bool
	is_map        bool
	is_chan       bool
	is_enum       bool
	is_struct     bool
	is_alias      bool
	indirections  u8
}

// EnumData describes a value of an enum, as `$for v in T.values` has it.
pub struct EnumData {
pub:
	name       string
	value      i64
	attrs      []string
	attributes []VAttribute
}

// FunctionParam describes a parameter of a method.
pub struct FunctionParam {
pub:
	typ  int
	name string
}

// FunctionData describes a method, as `$for m in T.methods` has it.
pub struct FunctionData {
pub:
	name        string
	location    string
	attrs       []string
	attributes  []VAttribute
	args        []FunctionParam
	return_type int
	typ         int
}

// VariantData describes a variant of a sum type, as
// `$for v in T.variants` has it.
pub struct VariantData {
pub:
	typ int
}

// VAssertMetaInfo describes a failed assertion.
pub struct VAssertMetaInfo {
pub:
	fpath   string // the file of the assertion
	line_nr int    // its line, from 0
	fn_name string // the function that it is in
	src     string // its source
	op      string // its operator, such as `==`, or `call`
	llabel  string // the source of its left side
	rlabel  string // the source of its right side
	lvalue  string // the value of its left side
	rvalue  string // the value of its right side
	message string // its message
	has_msg bool   // whether it has a message
}

// free frees the strings of `ami`.
@[unsafe]
pub fn (ami &VAssertMetaInfo) free() {
	unsafe {
		ami.fpath.free()
		ami.fn_name.free()
		ami.src.free()
		ami.op.free()
		ami.llabel.free()
		ami.rlabel.free()
		ami.lvalue.free()
		ami.rvalue.free()
		ami.message.free()
	}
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
