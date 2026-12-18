// As with the official compiler, the variants of a variant of a sum that
// is a sum itself are tested, matched and narrowed to through it.
module main

struct A {
	a int
}

struct B {
	b int
}

struct C {
	c int
}

type DD = A | B

type EE = C | DD

fn main() {
	e := EE(DD(A{1}))
	println(e is A)
	println(e is DD)
	if e is A {
		println(e.a)
	}
	f := EE(A{2})
	println(f is DD)
	test2()
	match f {
		A { println('A ${f.a}') }
		B { println('B') }
		C { println('C') }
	}
}

fn describe(e EE) string {
	return match e {
		C { 'C:${e.c}' }
		B { 'B:${e.b}' }
		A { 'A:${e.a}' }
	}
}

fn other(e EE) string {
	if e !is A {
		return 'not A'
	}
	return 'A ${e.a}'
}

fn test2() {
	println(describe(EE(C{3})))
	println(describe(EE(DD(B{4}))))
	println(describe(EE(A{5})))
	println(other(EE(B{6})))
	println(other(EE(A{7})))
}

// { dg-do run }
// { dg-output-file "sum-nested-variant-1.out" }
