// { dg-do run }
// Threads refer to the values that they get for `mut a ?T` parameters too,
// and so do closures that capture such parameters, as V's documentation has
// it.
struct Foo {
mut:
	n int
}

fn add(mut a ?Foo, by int) {
	if mut v := a {
		v.n += by
	}
}

fn capture(mut a ?[]int) {
	f := fn [mut a] () {
		if mut v := a {
			v << 3
		}
	}
	f()
	g := fn [mut a] () {
		a = [9]
	}
	if a == none {
		g()
	}
}

fn main() {
	mut fs := [Foo{1}, Foo{2}, Foo{3}]
	mut ts := []thread{}
	for i in 0 .. fs.len {
		ts << spawn add(mut fs[i], (i + 1) * 10)
	}
	ts.wait()
	println(fs.map(it.n))
	mut o := ?Foo(Foo{5})
	t := spawn add(mut o, 7)
	t.wait()
	println(o)
	mut x := [1, 2]
	capture(mut x)
	println(x)
	mut y := ?[]int([4])
	capture(mut y)
	println(y)
	mut z := ?[]int(none)
	capture(mut z)
	println(z)
}

// { dg-output-file "mut-option-spawn-1.out" }
