// Constants whose values are constant data, such as fixed arrays and
// structs, have them statically, in read-only memory, not from the module's
// initialization function.
// { dg-options "-fdump-tree-gimple" }
module main

struct Point {
	x int
	y int
	n string
}

const table = [u32(1), 2, 3, 4, 5, 6, 7, 8]!
const origin = Point{1, 2, 'origin'}

fn main() {
	println(u32(origin.y) + table[3] + u32(origin.n.len))
}

// { dg-final { scan-assembler "\\.section\[ \t\]+\\.rodata" } }
// { dg-final { scan-tree-dump-not "main__table = " "gimple" } }
// { dg-final { scan-tree-dump-not "main__table\\\[\[0-9\]+\\\] = " "gimple" } }
// { dg-final { scan-tree-dump-not "main__origin = " "gimple" } }
