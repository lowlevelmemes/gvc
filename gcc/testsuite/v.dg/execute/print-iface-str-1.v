// An interface that declares str() prints with its name in an option and
// behind a reference, and as what str() gives elsewhere, as with the
// official compiler.
interface Nested {
	str() string
}

interface Plain {
	name string
}

struct Leaf {
	name string
}

fn (l Leaf) str() string {
	return l.name
}

struct Holder {
	a Nested
	b ?Nested
	c []Nested
	d map[string]Nested
	e []?Nested
}

struct H {
	a &Nested
	b &Plain
}

fn main() {
	m := Nested(Leaf{'x'})
	p := Plain(Leaf{'y'})
	h := Holder{
		a: m
		b: m
		c: [m]
		d: {
			'k': m
		}
		e: [?Nested(m), none]
	}
	println(h)
	println([?Nested(m)])
	println({
		'k': ?Nested(m)
	})
	println(&m)
	println(&p)
	println('${&m} ${&p}')
	println([&m])
	println([&p])
	println(H{
		a: &m
		b: &p
	})
	o := ?&Nested(&m)
	println(o)
	q := ?Plain(p)
	println(q)
	mm := &m
	pp := &mm
	println(pp)
}

// { dg-do run }
// { dg-output-file "print-iface-str-1.out" }
