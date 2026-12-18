fn C.atomic_load_u32(voidptr) u32
fn C.atomic_store_u32(voidptr, u32)
fn C.atomic_fetch_add_u32(voidptr, u32) u32
fn C.atomic_compare_exchange_strong_u32(voidptr, voidptr, u32) bool

@[unsafe]
fn counter() int {
	mut static x := 42
	x++
	return x
}

fn f() int {
	return unsafe { counter() }
}

@[if trace_logs ?]
fn elog(s string) {
	eprintln(s)
}

fn factorial(n u32) u32 {
	if dump(n <= 1) {
		return dump(1)
	}
	return dump(n * factorial(n - 1))
}

fn read() int {
	defer {
		r := $res()
		println('result: ${r}')
	}
	return 42
}

fn multi() (bool, string) {
	defer {
		r0 := $res(0)
		r1 := $res(1)
		println('res: ${r0} ${r1}')
	}
	return true, 'TestUser'
}

fn main() {
	mut atom := u32(0)
	C.atomic_store_u32(&atom, 17)
	println(C.atomic_load_u32(&atom))
	println(C.atomic_fetch_add_u32(&atom, 3))
	println(atom)
	mut cmp := u32(20)
	println(C.atomic_compare_exchange_strong_u32(&atom, &cmp, 99))
	println(atom)
	println(f())
	println(f())
	elog('should not print')
	println(factorial(3))
	println(read())
	ok, name := multi()
	println('${ok} ${name}')
	big := u128(1) << 100
	println(big)
	println(big.hex())
	println((u128(1) << 127) * u128(2))
	println(i128(-8) >> 1)
	println(u128(31732946804115296442105984367))
	println('12345'.u128())
	println(@FN)
	println(@MOD)
	println(@LINE)
	println(@FILE.ends_with('misc2.v'))
	println(@OS.len > 0)
	$if linux || macos || bsd {
		println('on unix')
	}
	os_name := $if windows { 'Windows' } $else { 'UNIX' }
	println(os_name)
	$if debug {
		println('debug')
	} $else {
		println('not debug')
	}
	$if my_flag ? {
		println('my_flag')
	}
	println($d('my_i64', 1024))
	println($d('my_string', 'V'))
}

// { dg-do run }
// { dg-skip-if "the output depends on the debug flag" { *-*-* } { "-g" } { "" } }
// { dg-output-file "misc2.out" }
