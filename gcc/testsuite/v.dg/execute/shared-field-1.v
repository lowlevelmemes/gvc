// Shared struct fields are used in lock and rlock blocks, a struct literal
// gives each its own lock, and shared fields and globals are passed to
// shared parameters.
module main

struct Counter {
mut:
	n int
}

struct Stats {
mut:
	counter shared Counter
	items   shared []int
	names   shared map[string]int
}

__global (
	total shared Counter
)

fn bump(shared c Counter) {
	lock c {
		c.n++
	}
}

fn main() {
	mut s := Stats{
		items: [1, 2]
	}
	lock s.counter, s.items {
		s.counter.n = 5
		s.items << 3
	}
	lock s.names {
		s.names['a'] = 1
	}
	bump(shared s.counter)
	bump(shared total)
	rlock s.counter, s.items, s.names {
		println(s.counter.n)
		println(s.items)
		println(s.names)
	}
	rlock total {
		println(total.n)
	}
	t := Stats{}
	rlock t.items {
		println(t.items.len)
	}
}

// { dg-do run }
// { dg-output-file "shared-field-1.out" }
