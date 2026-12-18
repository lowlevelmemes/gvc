// { dg-do run }
// { dg-output-file "ref-format-s-1.out" }

type StringPointerAlias = &string

type IntPointerAlias = &int

struct Point {
	x int
}

fn main() {
	// `s` formats what a reference refers to, after `&`, or within a
	// width without it.
	s := 'hi'
	sp := StringPointerAlias(&s)
	println('${sp:s}')
	println('[${sp:6s}]')
	println('[${sp:-6s}]')
	p := &s
	println('${p:s}')
	i := 42
	ip := IntPointerAlias(&i)
	println('${ip:s}')
	println('${ip:d}')
	pt := &Point{3}
	println('${pt:s}')
}
