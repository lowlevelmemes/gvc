// The values of $d() are compile-time constants: they size fixed arrays,
// directly or through a constant, and keep the type int that the official
// compiler gives them, also when they are negative.
module main

const jobs = $d('jobs', 4)
const depth = $d('depth', 2)

struct Job {
	id int
}

struct Pool {
	slots [jobs]Job
}

fn main() {
	a := [$d('jobs', 4)]Job{}
	println(a.len)
	b := [jobs]int{}
	println(b.len)
	p := Pool{}
	println(p.slots.len)
	c := [depth * 3]u8{}
	println(c.len)
	println(typeof(jobs).name)
	offset := $d('offset', 0)
	println(offset)
	println(typeof(offset).name)
	println($d('name', 'x'))
}

// { dg-do run }
// { dg-options "-Djobs=7 -Doffset=-5" }
// { dg-output-file "comptime-d-size-1.out" }
