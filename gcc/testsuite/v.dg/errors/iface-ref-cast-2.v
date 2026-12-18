// Reading an interface value as a type that it may not hold is only
// allowed in unsafe code.
module main

interface Img {
	frames() int
}

struct Anim {
	n int
}

fn (a &Anim) frames() int {
	return a.n
}

fn main() {
	d := Img(&Anim{3})
	p := &Anim(d) // { dg-error "reading the interface value as a 'Anim', which it may not hold, is only allowed in 'unsafe' code" }
	println(p.n)
}
