// `T.unaliased_typ` in `$if` is what the type T is an alias of, or T
// itself, as with the official compiler.
module main

enum Color {
	a
}

struct S {}

type Al = Color
type Al2 = Al
type Users = map[string]int

fn kind[T]() string {
	$if T.unaliased_typ is $struct {
		return 'struct'
	} $else $if T.unaliased_typ is $enum {
		return 'enum'
	} $else $if T.unaliased_typ is $int {
		return 'int'
	} $else $if T.unaliased_typ is $map {
		return 'map'
	} $else {
		return 'other'
	}
}

fn main() {
	println(kind[Color]())
	println(kind[S]())
	println(kind[Al]())
	println(kind[Al2]())
	println(kind[int]())
	println(kind[Users]())
	println(kind[string]())
}

// { dg-do run }
// { dg-output-file "comptime-unaliased-1.out" }
