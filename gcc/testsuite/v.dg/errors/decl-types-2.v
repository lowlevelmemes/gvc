// Types that are made of themselves, and generic ones without arguments.
// { dg-do compile }

type Own = Own // { dg-error "a type alias cannot refer to itself: 'Own'" }
type First = Second // { dg-error "alias 'First' forms a cycle through 'Second'" }
type Second = First // { dg-error "alias 'Second' forms a cycle through 'First'" }
type Nested = []Nested // { dg-error "recursive declarations of aliases are not allowed: the alias 'Nested' is used in the array" }
type Table = map[string]&Table // { dg-error "recursive declarations of aliases are not allowed: the alias 'Table' is used in the map value" }
type Taker = fn (Taker) // { dg-error "'Taker' cannot be a parameter as it references the fntype" }
type Giver = fn () Giver // { dg-error "'Giver' cannot be a return type as it references the fntype" }
type Holder = Holder | int // { dg-error "sum type cannot hold itself" }

struct Pair[T] {
	a T
	b T
}

struct Uses {
	p []Pair // { dg-error "'Pair' type is generic struct, must specify the generic type names, e.g. 'Pair.int.'" }
}

type Maybe = Pair | int // { dg-error "'Pair' type is generic struct, must specify the generic type names" }

fn take(p Pair) { // { dg-error "'Pair' type is generic struct, must specify the generic type names" }
}

fn (p Pair) first() int { // { dg-error "generic struct 'Pair' in fn declaration must specify the generic type names, e.g. 'Pair.T.'" }
	return 1
}

fn main() {
}
