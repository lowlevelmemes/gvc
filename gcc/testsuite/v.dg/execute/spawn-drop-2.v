// { dg-do run }
// { dg-output-file "spawn-drop-2.out" }
// Declarations of `_' discard the threads in their values.

import time

__global drops = 0

struct Res {
	id int
}

fn (mut r Res) drop() {
	drops += r.id
}

fn make(id int) Res {
	return Res{id}
}

fn wait_for(n int) {
	for _ in 0 .. 2000 {
		if drops == n {
			break
		}
		time.sleep(time.millisecond)
	}
	println(drops)
	drops = 0
}

fn pick(c bool) {
	_ := if c { spawn make(1) } else { spawn make(2) }
}

fn main() {
	_ := spawn make(4)
	wait_for(4)
	pick(true)
	wait_for(1)
	pick(false)
	wait_for(2)
	_ := match drops {
		0 { spawn make(8) }
		else { spawn make(16) }
	}
	wait_for(8)
	t := spawn make(32)
	println(t.wait().id)
	println(drops)
}
