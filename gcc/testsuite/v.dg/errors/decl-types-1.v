// What is wrong with a type is an error whether something uses it or not.
// { dg-do compile }

import time
import math { max, max } // { dg-error "cannot register symbol 'max', it was already imported" }
// { dg-warning "module 'math' is imported but never used" "" { target *-*-* } .-1 }
import os { File }

struct Point {
	x int
}

struct File { // { dg-error "cannot register type 'File', this type was already imported" }
	x int
}

struct Pair[T] {
	a T
	b T
}

struct Fields {
	a int
	a string // { dg-error "field name 'a' duplicate" }
	b (int, int) // { dg-error "cannot use multi return as field type" }
	c none // { dg-error "cannot use 'none' as field type" }
	d !int // { dg-error "struct field does not support storing a result" }
	e map[string]!int // { dg-error "cannot use Result type as map value type" }
	f Unknown // { dg-error "unknown type 'Unknown'" }
}

struct Keys {
	a map[Point]int // { dg-error "map key type 'Point' not supported" }
	b []map[string]map[time.Time]int // { dg-error "map key type 'time.Time' not supported" }
}

struct Twice {
	Point
	Point // { dg-error "cannot embed 'Point' more than once" }
}

type Number = int

struct Embeds {
	Number // { dg-error "'Number' .alias of 'int'. is not a struct" }
}

@[typedef]
struct Plain { // { dg-error "'typedef' attribute can only be used with C structs" }
}

struct Walker implements Number { // { dg-error "'Number' is not an interface type" }
}

interface Runner {
	run()
}

struct Sitter implements Runner { // { dg-error "'Sitter' does not implement interface 'Runner'" }
}

interface Speaker {
	speak()
	speak() // { dg-error "duplicate method 'speak'" }
	other Speaker // { dg-error "recursive interface fields are not allowed" }
	twice[T](x T) // { dg-error "non-generic interface 'Speaker' cannot define a generic method" }
}

type Nothing = none // { dg-error "cannot create a type alias of 'none' as it is a value" }
type Failing = !int // { dg-error "cannot make an alias of Result type" }
type Deep = ??int // { dg-error "nested option type '..int' is not supported" }
type Both = !?int // { dg-error "the type must be Option or Result" "" { target *-*-* } .-0 }
// { dg-error "cannot make an alias of Result type" "" { target *-*-* } .-1 }
type Callback = fn (int) int
type Again = Callback // { dg-error "type 'Callback' is an alias, use the original alias type 'fn .int. int' instead" }
type Same = Point | Point // { dg-error "sum type 'Same' cannot hold the type 'Point' more than once" }
type Results = !int | string // { dg-error "sum type cannot hold a Result type" }
type Absent = int | none // { dg-error "named sum type cannot have none as its variant" }
type Option = int | string // { dg-error "cannot register sum type 'Option', another type with this name exists" }

enum rune { // { dg-error "cannot register enum 'rune', another type with this name exists" }
	a
}

fn main() {
}
