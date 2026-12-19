// { dg-do run }
// Inferring the type parameters of a generic struct parameter from a
// reference to an instance, as `mut` arguments may be.
struct Digest {
	n int
}

fn new_digest() &Digest {
	return &Digest{
		n: 3
	}
}

struct Box[D] {
mut:
	d     D
	count int
}

fn new_box[D](f fn () D) &Box[D] {
	return &Box[D]{
		d: f()
	}
}

fn bump[D](mut b Box[D], by int) int {
	b.count += by
	return b.count
}

fn peek[D](b Box[D]) int {
	return b.count
}

fn main() {
	mut b := new_box(new_digest)
	println(bump(mut b, 2))
	println(bump(mut b, 5))
	println(peek(b))
	println(b.d.n)
}

// { dg-output-file "generic-mut-ref-infer-1.out" }
