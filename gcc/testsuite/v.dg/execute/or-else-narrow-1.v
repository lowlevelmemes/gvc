// As with the official compiler, where a condition joined by || does
// not hold, what each of its operands narrows where it does not hold is
// narrowed: `x == none` and `x !is T`, also for the right operand.
struct Aa {
	x int
}

struct Bb {}

type Ss = Aa | Bb

fn sum(first ?int, second ?int) int {
	return if first == none || second == none { 0 } else { first + second }
}

fn over(first ?int, second ?int) bool {
	return first == none || none == second || first + second > 3
}

fn both(s Ss, t Ss) int {
	if (s !is Aa) || t !is Aa {
		return -1
	} else {
		return s.x + t.x
	}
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
		return if m is Aa { m.x } else { -2 }
	}
}

fn main() {
	println(sum(1, 2))
	println(sum(none, 2))
	println(over(1, 2))
	println(over(2, 2))
	println(over(none, 0))
	println(both(Aa{1}, Aa{2}))
	println(both(Aa{1}, Bb{}))
	println(kept(Aa{5}))
}

// { dg-output-file "or-else-narrow-1.out" }
