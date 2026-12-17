// Compound assignments and ++ and -- modify only what may be modified, as
// plain assignments do.
module main

struct Pt {
	x int
mut:
	y int
}

fn bump(p &Pt) {
	p.y += 1 // { dg-error "cannot modify 'p.y': the value is immutable" }
}

fn main() {
	mut p := Pt{}
	p.x += 1 // { dg-error "field 'x' of struct 'Pt' is immutable" }
	p.x++ // { dg-error "field 'x' of struct 'Pt' is immutable" }
	p.y += 1
	q := Pt{}
	q.y *= 2 // { dg-error "cannot modify 'q.y': the value is immutable" }
	r := &p
	r.y -= 4 // { dg-error "cannot modify 'r.y': the value is immutable" }
	n := 1
	n += 1 // { dg-error "'n' is immutable, declare it with 'mut' to make it mutable" }
	bump(&p)
	println('${p} ${q} ${n}')
}
