// The interface value made for a mut interface argument outlives the call,
// as a function may keep the reference to it.
interface Res {
mut:
	n int
}

struct Pipe {
mut:
	n int
}

struct Handle {
mut:
	res &Res = unsafe { nil }
}

fn make_handle(mut res Res) &Handle {
	mut h := &Handle{}
	h.res = unsafe { res }
	return h
}

fn clobber() int {
	mut a := [64]u64{}
	for i in 0 .. 64 {
		a[i] = 0xdead
	}
	return int(a[3])
}

fn open_pipe() &Handle {
	mut p := &Pipe{
		n: 7
	}
	return make_handle(mut p)
}

fn main() {
	h := open_pipe()
	clobber()
	println(h.res.n)
}

// { dg-do run }
// { dg-output-file "iface-mut-arg.out" }
