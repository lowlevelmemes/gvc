// As with the official compiler, a value appended to an array of shared
// values gets a lock of its own, and `shared x := place` of a shared
// element or field shares its block, which a lock block locks.
struct Xyz {
mut:
	n int
}

struct Foo {
mut:
	bars []shared Xyz
}

struct Abc {
	a shared Xyz
}

fn main() {
	mut a := []shared Xyz{cap: 3}
	a << Xyz{
		n: 3
	}
	x := Xyz{
		n: 13
	}
	a << x
	shared p := a[0]
	shared q := a[1]
	lock q {
		q.n = -17
	}
	shared r := a[1]
	e := rlock p {
		p.n
	}
	f := rlock r {
		r.n
	}
	println('${e} ${f} ${x.n}')
	mut foo := Foo{}
	foo.bars << Xyz{
		n: 7
	}
	lock foo.bars[0] {
		foo.bars[0].n = 11
	}
	g := rlock foo.bars[0] {
		foo.bars[0].n
	}
	println(g)
	abc := Abc{
		a: Xyz{
			n: 1
		}
	}
	shared h := abc.a
	lock h {
		h.n = 5
	}
	k := rlock abc.a {
		abc.a.n
	}
	println(k)
}

// { dg-output-file "shared-append-1.out" }
