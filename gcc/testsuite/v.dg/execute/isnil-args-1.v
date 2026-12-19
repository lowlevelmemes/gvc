// { dg-do run }
// isnil takes its argument as any function takes a voidptr: variables, and
// parts of them, by their address.
struct St {
	n int
	p voidptr
}

const five = 5

fn is_null(v voidptr) bool {
	return v == unsafe { nil }
}

fn main() {
	zero := 0
	mut k := 3
	k++
	f := 0.0
	s := ''
	arr := []int{}
	st := St{}
	p := &st
	println('${isnil(zero)} ${isnil(k)} ${isnil(f)} ${isnil(s)} ${isnil(arr)}')
	println('${is_null(zero)} ${is_null(k)} ${is_null(f)} ${is_null(s)} ${is_null(arr)}')
	println('${isnil(st.n)} ${isnil(st.p)} ${isnil(p)} ${isnil(five)} ${is_null(five)}')
	println('${isnil(unsafe { nil })} ${isnil(voidptr(0))} ${isnil(0)}')
}

// { dg-output-file "isnil-args-1.out" }
