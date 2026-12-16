// Single capital letters are reserved for generic type parameters.
struct A {}

struct B {}

type S = A | B // { dg-error "single letter capital names are reserved" }

type N = Num(int) | Empty // { dg-error "single letter capital names are reserved" }

interface I { // { dg-error "single letter capital names are reserved" }
	f() int
}

enum E { // { dg-error "single letter capital names are reserved" }
	one
}

// A struct and a plain alias may use such a name.
struct M {}

type T = int

enum Empty {} // { dg-error "enum cannot be empty" }

fn main() {}
