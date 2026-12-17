// A mut parameter or receiver refers to the caller's value: it passes where
// a reference to it, or a voidptr, is expected, giving its address.

struct Timer {
mut:
	index int
}

__global (
	armed []&Timer
)

fn (mut this Timer) arm() {
	this.index = armed.len
	armed << this
}

fn take(p voidptr) u64 {
	return u64(p)
}

fn use_mut(mut t Timer) u64 {
	return take(voidptr(t))
}

fn ret_ref(mut t Timer) &Timer {
	return unsafe { t }
}

fn main() {
	mut t := &Timer{}
	t.arm()
	println(armed.len)
	println(voidptr(armed[0]) == voidptr(t))
	println(use_mut(mut t) == u64(voidptr(t)))
	println(voidptr(ret_ref(mut t)) == voidptr(t))
}

// { dg-do run }
// { dg-output-file "mut-ref.out" }
