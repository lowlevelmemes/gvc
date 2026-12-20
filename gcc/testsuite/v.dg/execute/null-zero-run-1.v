// Where a zero value would hold a null reference, safe code panics instead.
// { dg-do run }
// { dg-output-file "null-zero-run-1.out" }

struct Item {
	n int
}

struct Holder {
	p &Item
	n int
}

type Ref = &Item | int

type Plain = int | string

fn check(name string, f fn ()) {
	defer {
		if msg := recover() {
			println('${name}: ${msg}')
		}
	}
	f()
	println('${name}: no panic')
}

fn main() {
	check('map of structs', fn () {
		m := map[string]Holder{}
		println(m['x'].p.n)
	})
	check('map of sums', fn () {
		m := map[string]Ref{}
		x := m['x']
		println(x is int)
	})
	check('present key', fn () {
		it := Item{3}
		m := {
			'x': Holder{&it, 1}
		}
		println(m['x'].p.n)
		y := m['y'] or { Holder{&it, 2} }
		println(y.p.n)
	})
	check('map of plain sums', fn () {
		m := map[string]Plain{}
		println(m['x'])
	})
	check('closed channel', fn () {
		ch := chan &Item{cap: 1}
		ch.close()
		x := <-ch
		println(x.n)
	})
	check('closed channel with or', fn () {
		ch := chan &Item{cap: 1}
		ch.close()
		it := Item{4}
		x := <-ch or { &it }
		println(x.n)
	})
	check('closed channel of numbers', fn () {
		ch := chan int{cap: 1}
		ch.close()
		println(<-ch)
	})
	check('select', fn () {
		ch := chan Holder{cap: 1}
		ch.close()
		select {
			x := <-ch {
				println(x.p.n)
			}
		}
	})
	check('function of a map', fn () {
		m := map[string]fn (int) int{}
		println(m['x'](2))
	})
	check('threads', fn () {
		ts := []thread &Item{len: 2}
		println(ts.wait()[0].n)
	})
}
