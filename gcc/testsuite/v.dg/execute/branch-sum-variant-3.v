// A branch that gives the value its condition narrows gives the variant,
// so the if gives that variant and not the sum, as with the official
// compiler.
struct Tok {
	n int
}

struct Other {}

type Val = Other | Tok

fn pick(v Val) Tok {
	t := if v is Tok { v } else { Tok{24} }
	println(typeof(t).name)
	return t
}

fn main() {
	println(pick(Tok{3}).n)
	println(pick(Other{}).n)
}

// { dg-output-file "branch-sum-variant-3.out" }
