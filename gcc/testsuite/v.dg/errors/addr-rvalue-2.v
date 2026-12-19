// As with the official compiler, no address is taken of values that are
// no place, nor of their fields or elements: those of calls, literals,
// operations, matches and or-blocks, and of what `as` makes of a sum that
// is no place; nor of the fields of what `as` makes of a sum.
struct Pair {
mut:
	x   int
	y   int
	arr [2]int
}

type Val = int | Pair

fn mk(x int) Val {
	return Pair{
		x: x
		y: x + 1
	}
}

fn mkp(x int) Pair {
	return Pair{
		x: x
		y: x + 1
	}
}

fn mka(x int) []Pair {
	return [mkp(x)]
}

fn main() {
	a := 1
	o := ?int(4)
	p1 := &mkp(1) // { dg-error "cannot take the address of 'mkp.1.'" }
	p2 := &mkp(3).arr[1] // { dg-error "cannot take the address of" }
	p3 := &mka(4)[0] // { dg-error "cannot take the address of" }
	p4 := &mka(5)[0].y // { dg-error "cannot take the address of" }
	p5 := &(match a { // { dg-error "cannot take the address of" }
		1 { 8 }
		else { 9 }
	})
	p6 := &(mk(10) as Pair).y // { dg-error "cannot take the address of" }
	p7 := &'str' // { dg-error "cannot take the address of" }
	p8 := &(a * 2) // { dg-error "cannot take the address of" }
	p9 := &(-a) // { dg-error "cannot take the address of" }
	p10 := &1 // { dg-error "cannot take the address of" }
	p11 := &(o or { 0 }) // { dg-error "cannot take the address of" }
	p12 := unsafe { &mkp(2) } // { dg-error "cannot take the address of" }
	p13 := &(Val(Pair{ x: 1 }) as Pair).y // { dg-error "cannot take the address of" }
	v := Val(Pair{})
	p14 := &(v as Pair).y // { dg-error "cannot take the address of" }
	p15 := &(v as Pair).arr[1] // { dg-error "cannot take the address of" }
	_ = p1
	_ = p2
	_ = p3
	_ = p4
	_ = p5
	_ = p6
	_ = p7
	_ = p8
	_ = p9
	_ = p10
	_ = p11
	_ = p12
	_ = p13
	_ = p14
	_ = p15
}
