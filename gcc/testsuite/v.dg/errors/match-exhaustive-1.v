// As with the official compiler, a match without else on an enum, a sum
// or a bool has a branch for each of their values, through the variants
// of sums that are sums themselves, and one on a flag enum has else.
module main

enum Color {
	red
	green
	blue
}

@[flag]
enum Fl {
	a
	b
}

struct Aa {}

struct Bb {}

struct Cc {}

type Inner = Bb | Cc

type Sum = Aa | Inner | int

fn f(c Color, s Sum, n int, b bool, fl Fl) {
	match c { // { dg-error "match must be exhaustive \\(add match branches for: `.blue` or 'else {}' at the end\\)" }
		.red {}
		.green {}
	}
	match c {
		.red, .green {}
		.blue {}
	}
	match s { // { dg-error "add match branches for: `Inner` or" }
		Aa {}
		int {}
		Bb {}
	}
	match s {
		Aa {}
		int {}
		Bb {}
		Cc {}
	}
	match n {
		1 {}
	}
	match b { // { dg-error "add match branches for: `false` or" }
		true {}
	}
	match fl { // { dg-error "match must be exhaustive \\(add 'else {}' at the end\\)" }
		.a {}
		.b {}
	}
	x := match true { // { dg-error "add match branches for: `true`, `false` or" }
		n > 1 { 1 }
	}
	println(x)
}

fn main() {
	f(.red, Aa{}, 1, true, .a)
}
