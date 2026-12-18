// A block with defers gives the value of its last expression, unsafe block
// or `$if`, which its defers run after, as with the official compiler.
module main

fn log(mut events []string, label string) !int {
	events << label
	return 1
}

fn f1(flag bool, mut events []string) int {
	return if flag {
		defer {
			events << 'defer'
		}
		events << 'body'
		5
	} else {
		0
	}
}

fn f2(flag bool, mut events []string) !int {
	return if flag {
		defer {
			events << 'defer'
		}
		log(mut events, 'value')!
	} else {
		0
	}
}

fn f3(n int, mut events []string) string {
	s := match n {
		1 {
			defer {
				events << 'one done'
			}
			events << 'one'
			'uno'
		}
		else {
			'other'
		}
	}
	return s
}

fn f4(mut events []string) int {
	x := $if windows {
		0
	} $else {
		defer {
			events << 'outer'
		}
		unsafe {
			defer {
				events << 'inner'
			}
			5
		}
	}
	return x
}

fn f5(mut events []string) ?int {
	return $if windows {
		1
	} $else {
		defer {
			events << 'outer'
		}
		$if !windows {
			events << 'tail'
			none
		} $else {
			2
		}
	}
}

fn main() {
	mut ev := []string{}
	println(f1(true, mut ev))
	println(ev)
	mut ev2 := []string{}
	println(f2(true, mut ev2) or { -1 })
	println(ev2)
	mut ev3 := []string{}
	println(f3(1, mut ev3))
	println(ev3)
	mut ev4 := []string{}
	println(f4(mut ev4))
	println(ev4)
	mut ev5 := []string{}
	println(f5(mut ev5))
	println(ev5)
}

// { dg-do run }
// { dg-output-file "defer-value-1.out" }
