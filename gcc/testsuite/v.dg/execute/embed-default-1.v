// { dg-output-file "embed-default-1.out" }
// Embedded structs with default values.
struct Inner {
	a int
	b int
}

struct Outer {
	Inner = Inner{
		a: 3
		b: 4
	}
	c int
}

struct Mid {
	Inner
}

struct Deep {
	Mid = Mid{
		Inner: Inner{
			a: 1
			b: 2
		}
	}
}

fn main() {
	o := Outer{}
	println('${o.a} ${o.b} ${o.c}')
	p := Outer{
		b: 7
		c: 1
	}
	println('${p.a} ${p.b} ${p.c}')
	q := &Outer{
		a: 9
	}
	println('${q.a} ${q.b}')
	r := Outer{
		Inner: Inner{
			a: 5
		}
	}
	println('${r.a} ${r.b}')
	d := Deep{
		a: 6
	}
	println('${d.a} ${d.b}')
	e := Deep{}
	println('${e.a} ${e.b}')
}
