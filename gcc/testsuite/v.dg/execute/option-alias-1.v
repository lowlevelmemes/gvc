// As with the official compiler, options of a type under another alias
// are the same.
type I64 = i64

type Name = string

struct Ss {
	a int
}

type SsAlias = Ss

fn take(x ?I64) i64 {
	return x or { -1 }
}

fn take2(x ?i64) i64 {
	return x or { -2 }
}

fn take3(x ?Name) string {
	return x or { 'none' }
}

fn take4(x ?SsAlias) int {
	v := x or { return -4 }
	return v.a
}

fn ret() ?I64 {
	a := ?i64(5)
	return a
}

fn main() {
	a := ?i64(7)
	println(take(a))
	b := ?I64(8)
	println(take2(b))
	println(take(?i64(none)))
	c := ?string('n')
	println(take3(c))
	d := ?Ss(Ss{4})
	println(take4(d))
	println(ret()?)
	mut e := ?I64(none)
	e = a
	println(e?)
}

// { dg-do run }
// { dg-output-file "option-alias-1.out" }
