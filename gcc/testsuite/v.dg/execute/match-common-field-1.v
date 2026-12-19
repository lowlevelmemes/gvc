// As with the official compiler, a match branch of several variants of a sum
// type can read the fields that they all have, as the whole sum can read
// those that all its variants have.
module main

struct Aa {
	text string
	n    int
}

struct Bb {
	text string
}

struct Cc {
	other int
}

type Ss = Aa | Bb | Cc
type Tt = Aa | Bb

fn describe(v Ss) string {
	return match v {
		Aa, Bb { 'ab:${v.text}' }
		Cc { 'c:${v.other}' }
	}
}

fn all(t Tt) string {
	return t.text
}

fn main() {
	println(describe(Ss(Aa{'x', 1})))
	println(describe(Ss(Bb{'y'})))
	println(describe(Ss(Cc{7})))
	println(all(Tt(Bb{'z'})))
}

// { dg-output-file "match-common-field-1.out" }
