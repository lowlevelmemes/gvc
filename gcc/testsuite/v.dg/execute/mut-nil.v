// A mut parameter compares with nil as the reference to the caller's value
// that it is.
struct TS {
mut:
	sec i64
}

fn f(mut rem TS) bool {
	if rem != unsafe { nil } {
		rem.sec = 5
		return true
	}
	return false
}

fn main() {
	mut t := TS{}
	println(f(mut t))
	println(t.sec)
}

// { dg-do run }
// { dg-output-file "mut-nil.out" }
