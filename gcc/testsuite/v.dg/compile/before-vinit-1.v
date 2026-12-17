// A freestanding program without fn main, whose entry point runs before the
// V run time is initialized, and initializes it with C._vinit_caller(), for
// which the program has a definition.  Up to that call, @[before_vinit] code
// may use @[before_vinit] functions and methods, generic ones included, C
// functions, constants and globals that have their values statically, fixed
// arrays, string literals, and what panics.
// { dg-options "-ffreestanding -fno-v-main" }
module main

import bvinitok

struct Point {
	x int
	y int
}

const table = [u8(1), 2, 3]!
const origin = Point{1, 2}
const limit = 10
const name = 'vinix'

__global (
	ready bool
	pt    = Point{3, 4}
)

@[_linker_section: '.requests']
__global (
	volatile request = Point{5, 6}
)

fn C._vinit_caller()

fn C.puts(s &char) int

@[before_vinit]
fn helper(i int) int {
	if i > 100 {
		panic('too far')
	}
	return int(table[i]) + origin.x + limit + name.len
}

@[before_vinit]
@[export: 'kentry']
pub fn kentry() {
	mut l := bvinitok.Lock.new()
	l.acquire()
	mut n := helper(1) + bvinitok.ident[int](request.x) + int(bvinitok.counter)
	if ready {
		n += pt.y
	}
	unsafe { C.puts(c'early') }
	C._vinit_caller()
	l.release()
	println('initialized: ${n}')
}

// { dg-final { scan-assembler "_vinit_caller:" } }
// { dg-final { scan-assembler "kentry:" } }
// { dg-final { scan-assembler "\\.requests" } }
