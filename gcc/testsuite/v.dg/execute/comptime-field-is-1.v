// `$if f is T` of the variable of `$for f in T.fields` tests the type of
// the field, as `f.typ is T` does, as with the official compiler.
module main

struct Link {
	name string
	n    int
	p    &int = unsafe { nil }
}

type Node = string | int | map[string]Node

fn check[T]() {
	$for f in T.fields {
		$if f is string {
			println('${f.name} is string')
		} $else $if f is int {
			println('${f.name} is int')
		} $else $if f is $pointer {
			println('${f.name} is a pointer')
		}
	}
}

fn decode[T](mut t T, values map[string]Node) {
	$for f in T.fields {
		if val := values[f.name] {
			$if f is string {
				if val is string {
					t.$(f.name) = val
				}
			} $else $if f is int {
				if val is int {
					t.$(f.name) = val
				}
			}
		}
	}
}

fn main() {
	check[Link]()
	m := {
		'name': Node('1')
		'n':    Node(5)
	}
	mut link := Link{}
	decode[Link](mut link, m)
	println('${link.name} ${link.n}')
}

// { dg-do run }
// { dg-output-file "comptime-field-is-1.out" }
