// { dg-do run }
// The errors of failed results live on the heap where their address is taken.
fn fail(message string) !int {
	return error(message)
}

fn collect(mut out []&IError) {
	fail('outer') or {
		out << &err
		fail('inner') or { out << &err }
	}
	if _ := fail('guard') {
		println('no')
	} else {
		out << &err
	}
}

fn returned() &IError {
	fail('returned') or { return &err }
	return unsafe { nil }
}

fn clobber(n int) int {
	mut a := [64]int{}
	for i in 0 .. 64 {
		a[i] = n + i
	}
	return a[n % 64]
}

fn main() {
	mut out := []&IError{}
	collect(mut out)
	r := returned()
	println(clobber(3))
	for e in out {
		println(e.msg())
	}
	println(r.msg())
}

// { dg-output-file "err-addr-1.out" }
