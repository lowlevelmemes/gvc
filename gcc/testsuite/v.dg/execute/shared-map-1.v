// A single operation on a shared map locks it by itself: a statement that
// changes the map for the whole statement, a read for the read.  This
// holds for shared variables, parameters, globals and struct fields, and
// a struct literal gives a shared field a lock of its own.
module main

struct Stats {
mut:
	hits shared map[string]int
}

__global (
	totals shared map[string]int
)

fn bump(shared m map[string]int, n int) {
	for _ in 0 .. n {
		m['k']++
		m['j'] = m['j'] + 1
		if 'k' in m && m.len > 0 {
			_ := m['k'] or { 0 }
		}
	}
}

fn bump_field(s &Stats, n int) {
	for _ in 0 .. n {
		s.hits['x'] += 1
	}
}

fn bump_global(n int) {
	for _ in 0 .. n {
		totals['g'] += 2
	}
}

fn main() {
	shared m := map[string]int{}
	mut threads := []thread{}
	for _ in 0 .. 4 {
		threads << spawn bump(shared m, 5000)
	}
	threads.wait()
	println(m['k'])
	println(m['j'])
	s := &Stats{}
	mut ts := []thread{}
	for _ in 0 .. 4 {
		ts << spawn bump_field(s, 5000)
	}
	ts.wait()
	println(s.hits['x'])
	mut gs := []thread{}
	for _ in 0 .. 4 {
		gs << spawn bump_global(5000)
	}
	gs.wait()
	println(totals['g'])
	m.delete('j')
	println(m.keys())
	println(m.values())
	println(m.clone())
	m.clear()
	println(m.len)
	other := Stats{
		hits: {
			'a': 1
		}
	}
	println(other.hits['a'])
	lock other.hits {
		other.hits['b'] = 2
	}
	rlock other.hits {
		for k, v in other.hits {
			println('${k}: ${v}')
		}
	}
}

// { dg-do run }
// { dg-output-file "shared-map-1.out" }
