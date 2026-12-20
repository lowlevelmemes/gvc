// The garbage collector looks for references where they are aligned, and
// references refer to what is aligned.
@[packed]
struct Bad {
	a u8
	s string // { dg-error "field 's' of the '@.packed.' struct 'Bad' holds references where they are not aligned, which the garbage collector does not see" }
}

@[packed]
struct BadSize { // { dg-error "the '@.packed.' struct 'BadSize' holds references, which are not aligned in an array of it" }
	s string
	a u8
}

@[packed]
struct Raw {
	a u16
	p voidptr
}

@[packed]
struct Good {
	s string
	a u64
	b u16
	c u32
	d u16
}

fn main() {
	g := Good{}
	r := &g.c // { dg-error "cannot take the address of 'g.c' outside 'unsafe', as it is not aligned in its packed struct" }
	s := &g.a
	t := unsafe { &g.c }
	println('${Bad{}} ${BadSize{}} ${Raw{}.a} ${*r} ${*s} ${*t}')
}
