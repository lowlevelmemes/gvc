// Anonymous structs print as `struct {`, as with the official compiler, and
// unions without their members, which it reads all of, whichever holds the
// value.
module main

struct Book {
	author struct {
		name string
		age  int
	}
	data union {
		number u64
		text   string
	}
	title string
}

fn main() {
	b := Book{
		author: struct {
			name: 'Sam'
			age:  24
		}
		title: 'T'
	}
	println(b)
	e := struct {
		x: 1
	}
	println(e)
}

// { dg-output-file "anon-struct-str-1.out" }
