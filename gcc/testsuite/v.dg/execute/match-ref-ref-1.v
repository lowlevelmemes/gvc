// As with the official compiler, `&&T` is a type pattern of a match, of a
// variant that is a reference to a reference, also of a generic struct.
struct E {
	value int
}

type MV = E | &E | &&E

struct G[T] {
	value T
}

type GV = G[int] | &G[int] | &&G[int]

fn f(value MV) int {
	return match value {
		E { value.value }
		&E { value.value + 10 }
		&&E { (**value).value + 20 }
	}
}

fn g(value GV) int {
	return match value {
		G[int] { value.value }
		&G[int] { value.value + 10 }
		&&G[int] { (**value).value + 20 }
	}
}

fn main() {
	e := E{1}
	p := &e
	pp := &p
	println(f(e))
	println(f(p))
	println(f(pp))
	ge := G[int]{2}
	gp := &ge
	gpp := &gp
	println(g(ge))
	println(g(gp))
	println(g(gpp))
	println(MV(pp) is &&E)
}

// { dg-output-file "match-ref-ref-1.out" }
