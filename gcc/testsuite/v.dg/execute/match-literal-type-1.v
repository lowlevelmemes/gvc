// As with the official compiler, a match whose first branch gives an
// integer literal has the type of the first later branch that gives
// something else, if that is a builtin integer of 32 bits or more, and
// is an int otherwise.  An alias of int is the type too, though typeof says
// int there with the official compiler.
enum Key {
	a
	b
}

type MyInt = int

fn main() {
	k := Key.b
	x := 7
	y := i64(5)
	p := u8(7)
	r := `x`
	u := u32(9)
	m := MyInt(4)
	a := match k {
		.a { 8 }
		else { i32(x) }
	}
	b := match k {
		.a { 8 }
		else { y }
	}
	c := match k {
		.a { 8 }
		.b { 9 }
		else { p }
	}
	d := match k {
		.a { 8 }
		else { r }
	}
	e := match k {
		.a { 8 }
		else { u }
	}
	f := match k {
		.a { 8 }
		else { m }
	}
	g := match k {
		.a { 1.5 }
		else { f32(x) }
	}
	h := match k {
		.a { -8 }
		else { u16(x) }
	}
	println('${typeof(a).name} ${typeof(b).name} ${typeof(c).name} ${typeof(d).name}')
	println('${typeof(e).name} ${typeof(f).name} ${typeof(g).name} ${typeof(h).name}')
	println('${a} ${b} ${c} ${d} ${e} ${f} ${g} ${h}')
}

// { dg-do run }
// { dg-output "i32 i64 int rune(\r\n|\n|\r)u32 MyInt f64 int(\r\n|\n|\r)7 5 9 x 9 4 7\\.0 7" }
