// A literal that gives fields of a struct embedded by reference has a copy of
// the default of that reference.
// { dg-do run }
// { dg-output-file "promoted-ref-default-1.out" }

@[heap]
struct Data {
	items []int
	name  string = 'own default'
	flag  bool
	n     int = 7
}

type DataRef = &Data

const empty = &Data{
	items: [1, 2]
	name:  'shared default'
	flag:  true
}

struct Fnt {
	DataRef = empty
}

struct Two {
	DataRef = empty
	tag int
}

fn main() {
	a := Fnt{
		items: [5]
	}
	println('${a.items} ${a.name} ${a.flag} ${a.n}')
	println('${empty.items} ${empty.name} ${empty.flag}')
	b := Fnt{}
	println('${b.items} ${b.name} ${b.flag}')
	println(voidptr(b.DataRef) == voidptr(empty))
	println(voidptr(a.DataRef) == voidptr(empty))
	c := Two{
		flag: false
		tag:  3
	}
	println('${c.items} ${c.name} ${c.flag} ${c.tag}')
}
