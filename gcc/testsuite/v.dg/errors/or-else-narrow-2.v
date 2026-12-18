// As with the official compiler, no other negation narrows, and what the
// right operand of || may replace is not narrowed where it does not hold.
struct Aa {
	x int
}

struct Bb {}

type Ss = Aa | Bb

fn conj(s Ss, t Ss) int {
	if !(s is Aa && t is Aa) {
		return -1
	}
	return s.x // { dg-error "has no field .x." }
}

fn paren(s Ss) int {
	if !(s is Aa) {
		return -1
	}
	return s.x // { dg-error "has no field .x." }
}

fn negnone(o ?int) int {
	if !(o != none) {
		return -1
	}
	return o + 1 // { dg-error "invalid operands to ...: ..int. and .int literal." }
}

fn retag(mut s Ss) bool {
	s = Bb{}
	return false
}

fn kept(s Ss) int {
	mut m := s
	if m !is Aa || retag(mut m) {
		return -1
	} else {
		return m.x // { dg-error "has no field .x." }
	}
}

fn main() {
	println(conj(Aa{1}, Aa{2}))
	println(paren(Aa{1}))
	println(negnone(1))
	println(kept(Aa{1}))
}
