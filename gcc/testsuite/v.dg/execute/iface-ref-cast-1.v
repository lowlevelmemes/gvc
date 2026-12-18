// &T(i) of an interface value reads what it holds as a T in unsafe code,
// also after an option of it is narrowed, and &T(x) of an interface value
// that a smart cast narrows to T refers to what it holds.
module main

interface Img {
	frames() int
}

@[heap]
struct Anim {
mut:
	n   int
	cur int
}

fn (a &Anim) frames() int {
	return a.n
}

fn advance(d Img) bool {
	if d is Anim {
		mut a := &Anim(d)
		a.cur++
		return true
	}
	return false
}

fn count(d ?Img) int {
	if d != none {
		a := unsafe { &Anim(d) }
		return a.n
	}
	return -1
}

fn main() {
	a := &Anim{
		n: 3
	}
	d := Img(a)
	advance(d)
	advance(d)
	println(a.cur)
	println(count(d))
	println(count(none))
	p := unsafe { &Anim(d) }
	println(p.n)
}

// { dg-do run }
// { dg-output "2(\r\n|\n|\r)3(\r\n|\n|\r)-1(\r\n|\n|\r)3" }
