// mut arguments are written with mut, and are mutable, also in unsafe code.
struct St {
mut:
	x int
}

fn f(mut s St) {
	s.x++
}

fn main() {
	mut a := St{}
	b := St{}
	unsafe {
		f(a) // { dg-error "takes a 'mut' argument here" }
		f(mut b) // { dg-error "'b' is immutable" }
	}
	println(a.x + b.x)
}
