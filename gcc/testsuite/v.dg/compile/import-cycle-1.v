// With -fv-import-cycles, modules may import each other in a cycle.
// { dg-options "-fv-import-cycles" }
module main

import cyca

fn main() {
	println(cyca.twice(cyca.Pair{ a: 1, b: 2 }))
}
