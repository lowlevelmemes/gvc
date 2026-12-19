// The structs in a global that is an array, or that a global struct holds in
// one, have locks for their shared fields, which the official compiler leaves
// out, so that its programs crash.
// { dg-do run }
// { dg-output-file "shared-field-global-1.out" }
struct Inner {
mut:
	n int
}

struct Holder {
mut:
	inner shared Inner
	seen  shared map[string]int
}

struct Outer {
mut:
	h Holder
	f [2]Holder
}

__global (
	arr [2]Holder
	out Outer
)

fn bump(mut h Holder) int {
	lock h.inner {
		h.inner.n += 5
	}
	h.seen['a'] = 3
	return rlock h.inner {
		h.inner.n
	}
}

fn main() {
	println(bump(mut arr[1]))
	println(bump(mut arr[0]))
	println(bump(mut arr[1]))
	println(bump(mut out.f[1]))
	println(bump(mut out.h))
	println(bump(mut out.f[1]))
}
