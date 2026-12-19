@[translated]
module main

// A translated file keeps C's rules for scalars: conversions between
// numbers, enums and bools, C's usual arithmetic conversions, shifts at
// the promoted width, V's int at the width of C's, C's types of wide
// literals, scalars and references as conditions, and fixed arrays and
// C string literals as C has them.

enum Code {
	zero
	one
}

enum Wide as u32 {
	high = 0xffff_ffff
}

type Flag = bool

struct Names {
	short [6]u8
	exact [3]i8
	ptr   &char
}

struct Holder {
mut:
	flag bool
}

fn to_int(value int) int {
	return value
}

fn to_bool(value f64) bool {
	return value
}

fn truncate(value f64) int {
	return value
}

fn bump(mut h Holder) {
	h.flag += 256
}

type IntPtr = &int

fn advance(mut cursor IntPtr) int {
	value := int(**cursor)
	unsafe {
		*cursor = &int(*cursor) + 1
	}
	return value
}

fn main() {
	mut value := int(0)
	value = Code.one
	println(value)
	value = true
	println(value)
	println(to_int(u32(0xffff_ffff)))
	println(to_int(Code.one) + to_int(true))
	println(to_bool(0.5))
	println(truncate(4.75))
	mut flag := false
	flag = 256
	println(flag)
	flag -= 1
	println(flag)
	flag++
	flag++
	println(flag)
	flag--
	println(flag)
	flag--
	println(flag)
	println(bool(2) && Flag(0.5))
	mut h := Holder{
		flag: 0.0
	}
	bump(mut h)
	println(h.flag)
	mut state := Code.zero
	state++
	println(state == Code.one)
	println(int(-1) < u32(1))
	println(i64(-1) < u32(1))
	println(int(-1) == Wide.high)
	println((u32(0) - int(1)) > i64(0))
	mut q := int(-3)
	q /= u32(2)
	println(q)
	forty := 40
	println(int(1) << forty)
	println(1 << 40)
	println(u16(2) << 16)
	println(i8(-1) >>> 1)
	println(typeof(true << 1).name)
	neg := -true
	println('${neg} ${typeof(neg).name}')
	hex := 0xffff_ffff
	dec := 4294967295
	println('${typeof(hex).name} ${typeof(dec).name} ${-0xffff_ffff}')
	println(hex + int(1))
	println(dec + int(1))
	println(Code.one * 4 + char(2))
	println(3 ^ true)
	b := false
	v1 := if b { b } else { 42 }
	v2 := if b { 1 } else { 2.5 }
	println('${v1} ${v2} ${typeof(v2).name}')
	mut n := 3
	mut count := 0
	for n {
		count++
		n--
	}
	println(count)
	p := &count
	if p && count {
		println('pointer and count')
	}
	if !Code.zero {
		println('zero is false')
	}
	names := Names{
		short: c'abc'
		exact: c'xyz'
		ptr:   c'ptr'
	}
	println(names.short)
	println(names.exact)
	println(int(names.ptr[1]))
	fixed := [11, 22, 33]!
	mut first := &int(0)
	first = fixed
	println(first[2])
	last := unsafe { &fixed[2] }
	println(last[-1])
	mut cursor := unsafe { &fixed[0] }
	println(advance(mut cursor))
	println(*cursor)
}

// { dg-output-file "translated-scalars-1.out" }
