// Branches that leave the function by a match on a variable of their own.
// { dg-do run }
// { dg-output-file "cond-exits-3.out" }

enum Kind {
	one
	two
}

struct Head {
	kind Kind
}

struct Pt {
	n int
}

type Ty = Pt | string
type Opt = int | string

fn by_enum(t Ty, h Head) int {
	if t !is Pt {
		own := h
		match own.kind {
			.one { return 1 }
			.two { return 2 }
		}
	}
	return t.n
}

fn by_sum(t Ty) int {
	if t !is Pt {
		own := Opt(5)
		match own {
			int { return own }
			string { return own.len }
		}
	}
	return t.n
}

fn by_bool(t Ty, b bool) int {
	if t !is Pt {
		own := !b
		match own {
			true { return 10 }
			false { return 20 }
		}
	}
	return t.n
}

fn by_value(t Ty) int {
	if t !is Pt {
		own := Kind.two
		match own {
			Kind.one { return 3 }
			Kind.two { return 4 }
		}
	}
	return t.n
}

fn no_exit(c int) string {
	if c > 0 {
		own := c + 1
		match own {
			2, 3 { return 'small' }
			4 { return 'four' }
		}
	}
	return 'other'
}

fn main() {
	p := Ty(Pt{7})
	s := Ty('abc')
	println('${by_enum(p, Head{})} ${by_enum(s, Head{.two})}')
	println('${by_sum(p)} ${by_sum(s)}')
	println('${by_bool(p, true)} ${by_bool(s, true)} ${by_bool(s, false)}')
	println('${by_value(p)} ${by_value(s)}')
	println('${no_exit(1)} ${no_exit(3)} ${no_exit(9)} ${no_exit(0)}')
}
