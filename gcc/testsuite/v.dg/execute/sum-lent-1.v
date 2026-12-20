// The payload of a sum, and the value of an option, that a call gets a
// reference to may be replaced while it runs, by one of another type: the call
// keeps its own, which is stored unless it was replaced.
// { dg-do run }
// { dg-output-file "sum-lent-1.out" }

struct Idle {
mut:
	n int
	p &int
}

struct Busy {
mut:
	x int
	y int
	a [2]Idle
}

type State = Busy | Idle

struct Machine {
mut:
	state State
	opt   ?Idle
	log   []string
}

fn (mut s Idle) next(mut m Machine) {
	s.n++
	m.log << 'idle ${s.n}'
	if s.n == 2 {
		m.state = Busy{0x1234, 0x1234, [Idle{1, s.p}, Idle{2, s.p}]!}
	}
	m.log << 'still ${*s.p}'
}

fn (mut s Busy) next(mut m Machine) {
	s.x++
	m.log << 'busy ${s.x}'
	if s.x == 0x1236 {
		m.state = Idle{0, s.a[0].p}
	}
}

fn (s &Idle) show(mut m Machine) {
	m.state = Busy{0x1234, 0x1234, [*s, *s]!}
	println('show ${*s.p}')
}

fn view(s &Idle, mut m Machine) {
	m.state = Busy{0x1234, 0x1234, [*s, *s]!}
	println('view ${*s.p}')
}

fn (mut s Idle) drop(mut m Machine) {
	m.opt = none
	s.n++
	println('option ${*s.p}')
}

fn (mut s Idle) replace(mut m Machine) {
	m.state = Idle{9, s.p}
	println('element ${*s.p}')
}

fn bump(mut s Idle) {
	s.n += 10
}

fn main() {
	v := 5
	mut m := &Machine{
		state: Idle{0, &v}
		opt:   Idle{0, &v}
	}
	for _ in 0 .. 6 {
		match mut m.state {
			Idle { m.state.next(mut m) }
			Busy { m.state.next(mut m) }
		}
	}
	println(m.log)
	m.state = Idle{0, &v}
	if mut m.state is Idle {
		bump(mut m.state)
	}
	if m.state is Idle {
		assert m.state.n == 10
		m.state.show(mut m)
	}
	m.state = Idle{0, &v}
	if m.state is Idle {
		view(m.state, mut m)
	}
	if mut m.state is Busy {
		m.state.a[1].replace(mut m)
	}
	if m.state is Idle {
		println(m.state.n)
	}
	if mut m.opt != none {
		m.opt.drop(mut m)
	}
	println(m.opt == none)
}
