// The official compiler lets references of instances of generic structs, of
// what they hold, and of C's pointer types start out null.
struct Node {
	x int
}

struct Holder {
	p &Node
}

struct Value[T] {
	val T
}

struct Ref[T] {
	val &T
	own &Node
}

struct Wrap[T] {
	h Holder
	v T
}

struct CPtrs {
	n int
	c charptr
	b byteptr
}

fn make_value[T]() Value[T] {
	return Value[T]{}
}

fn make_ref[T]() Ref[T] {
	return Ref[T]{}
}

fn make_wrap[T]() Wrap[T] {
	return Wrap[T]{}
}

fn zero[T]() T {
	return $zero(T)
}

fn main() {
	println(isnil(make_value[&Node]().val))
	r := make_ref[Node]()
	println(isnil(r.val) && isnil(r.own))
	println(isnil(make_wrap[int]().h.p))
	println(isnil(zero[Holder]().p))
	c := CPtrs{
		n: 4
	}
	println(isnil(c.c) && isnil(c.b))
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "strict-null-fields-1.out" }
