// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// Options of references that are none.
struct Pt {
	x int
}

struct H {
	p ?&Pt
}

fn none_ref() ?&Pt {
	return none
}

fn some_ref() ?&Pt {
	return &Pt{3}
}

fn none_val() ?Pt {
	return none
}

fn main() {
	a := none_ref()
	println(a)
	println('${a}')
	println(none_ref())
	println('${none_ref()}')
	b := some_ref()
	println(b)
	println('${b}')
	c := ?&Pt(none)
	println(c)
	h := H{}
	println(h.p)
	println('${h.p}')
	println(h)
	d := [?&Pt(none), ?&Pt(&Pt{4})]
	println(d)
	println(d[0])
	e := ?&int(none)
	println(e)
	f := ?&string(none)
	println('${f}')
	g := none_val()
	println(g)
}

// { dg-output-file "strict-print-optref-1.out" }
