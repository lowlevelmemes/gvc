// Atomic variables, fields and globals: their stores and their changes in
// place are atomic, so concurrent increments lose nothing; a closure
// captures an atomic copy, which each call starts from, and shares shared
// variables.
module main

__global (
	total atomic u64
)

struct Counter {
mut:
	n    atomic int
	hits atomic u32
	on   atomic bool
	sum  atomic f64
}

struct Box {
mut:
	v int
}

fn work(mut c Counter, done chan bool) {
	for _ in 0 .. 20000 {
		c.n++
		c.hits += 2
		c.sum += 0.5
		total++
	}
	done <- true
}

fn main() {
	atomic a := 0
	a++
	a += 5
	a *= 3
	a -= 1
	a <<= 1
	println(a)
	a = 7
	println(a)
	f := fn [atomic a] () int {
		a++
		a += 2
		return a
	}
	println(f())
	println(f())
	println(a)

	mut c := &Counter{}
	done := chan bool{cap: 8}
	for _ in 0 .. 8 {
		spawn work(mut c, done)
	}
	for _ in 0 .. 8 {
		_ = <-done
	}
	c.on = true
	println('${c.n} ${c.hits} ${c.on} ${c.sum} ${total}')
	c.n--
	c.hits ^= 0xff
	c.hits |= 1
	c.hits &= 0xfff
	println('${c.n} ${c.hits}')

	shared b := Box{}
	g := fn [shared b] () {
		lock b {
			b.v++
		}
	}
	g()
	g()
	rlock b {
		println(b.v)
	}
	shared m := map[string]int{}
	k := fn [shared m] () {
		lock m {
			m['x']++
		}
	}
	k()
	k()
	rlock m {
		println(m)
	}
	$for fld in Counter.fields {
		println('${fld.name} ${fld.is_atomic}')
	}
}

// { dg-output-file "atomic-1.out" }
