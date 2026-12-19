// The kinds that reflection gives fields are those of what options hold,
// shared fields share, which counts as an indirection, and references
// refer to.
type MyInt = int

type Arr = []int

struct Abc {
	x int
}

enum En {
	a
}

struct F {
	a  ?[]int
	b  ?map[int]int
	c  ?chan int = chan int{cap: 1}
	d  ?Abc
	e  shared Abc
	f  ?shared Abc
	g  ?MyInt
	h  ?En
	i  ?&int
	j  Arr
	k  ?Arr
	l  &Abc = unsafe { nil }
	m  ?&Abc
	n  shared []int
}

fn main() {
	$for f in F.fields {
		println('${f.name} arr=${f.is_array} map=${f.is_map} chan=${f.is_chan} struct=${f.is_struct} opt=${f.is_option} enum=${f.is_enum} shared=${f.is_shared} alias=${f.is_alias} ind=${f.indirections}')
	}
}

// { dg-output-file "reflect-field-kinds-1.out" }
