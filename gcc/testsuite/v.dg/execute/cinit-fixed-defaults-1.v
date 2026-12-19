// The defaults of the elements of fixed arrays of structs, also nested and
// with functions, are constants, which `@[cinit]` globals, initialized
// statically, take, as with the official compiler.
// { dg-options "-fv-unscoped-globals" }
@[has_globals]
module main

import math

enum Kind {
	first = 3
	second
}

fn first() int {
	return 7
}

struct Item {
mut:
	label    string = 'hello'
	empty    string
	callback fn () int    = first
	root     fn (f64) f64 = math.sqrt
	kind     Kind         = .first
}

struct Group {
mut:
	items [2]Item
}

struct Holder {
mut:
	group  Group
	groups [2]Group
	grid   [2][3]Kind
}

@[cinit]
__global defaults = Holder{}

fn main() {
	for group in [defaults.group, defaults.groups[0], defaults.groups[1]] {
		for item in group.items {
			println('${item.label} ${item.empty.len} ${item.callback()} ${item.root(9)} ${item.kind}')
		}
	}
	println(defaults.grid)
	mut local := Holder{}
	local.groups[1].items[0].label = 'changed'
	println(local.groups[1].items[0].label)
	println(local.groups[0].items[0].label)
	println(defaults.groups[1].items[0].label)
}

// { dg-output-file "cinit-fixed-defaults-1.out" }
