// sizeof of a value that a condition with || or a stored one narrows is that
// of its declared type, which typeof names.  The official compiler gives the
// size of a pointer for a parameter that is a sum.
// { dg-do run }
// { dg-output-file "weak-narrow-2.out" }

struct Big {
	a int
	b int
	c int
}

struct Small {
	s u8
}

type Ty = Big | Small

fn by_or(t Ty, skip bool) {
	if t !is Small || skip {
		return
	}
	println('${typeof(t).name} ${sizeof(t) == sizeof(Ty)}')
}

fn stored(t Ty) {
	small := t is Small
	if small {
		println('${typeof(t).name} ${sizeof(t) == sizeof(Ty)}')
	}
}

fn alone(t Ty) {
	if t is Small {
		println('${typeof(t).name} ${sizeof(t) == sizeof(Small)}')
	}
}

fn main() {
	t := Ty(Small{1})
	by_or(t, false)
	stored(t)
	alone(t)
}
