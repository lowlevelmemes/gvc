// { dg-do compile }
// Constants that are constant data get the same checks as other values.

struct Ref {
	p &int
	n int
}

struct Outer {
	r Ref // { dg-error "reference field 'Ref.p' must be initialized" }
}

struct Fun {
	f fn () int
}

const empty = Ref{} // { dg-error "reference field 'Ref.p' must be initialized" }
const partial = Ref{ // { dg-error "reference field 'Ref.p' must be initialized" }
	n: 5
}
const nested = Outer{}
const function = Fun{} // { dg-error "uninitialized .fn. struct fields" }
const given = Ref{
	p: unsafe { nil }
}

fn main() {
	println('${empty.n} ${partial.n} ${nested.r.n} ${given.n}')
	println(function.f())
}
