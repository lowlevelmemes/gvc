// { dg-do run }
// { dg-output-file "fn-type-name-1.out" }

struct Note {
	f int
}

fn a(n &Note, x f32) f32 {
	return x + f32(n.f)
}

fn b(mut n Note, x &int) &int {
	return x
}

fn c(n []&Note, m map[string]&int) ?&Note {
	return none
}

fn main() {
	// The name of a reference parameter of a function type drops one
	// `&`, as with the official compiler.
	x := a
	println('${x}')
	println(typeof(x).name)
	y := b
	println(y)
	z := c
	println(typeof(z).name)
	w := fn (p &&Note) {}
	println(w)
	// Which does not make them the type of a value parameter.
	v := fn (n Note, x f32) f32 {
		return x
	}
	println(typeof(x).idx == typeof(v).idx)
}
