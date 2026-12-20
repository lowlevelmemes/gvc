// A missing key gives a place in a map a value of zeros, but none with a null
// reference in safe code.
// { dg-do run }
// { dg-output-file "map-place-missing-1.out" }

struct Item {
mut:
	n int
	p &int
}

struct Plain {
mut:
	n int
	s string
}

fn (mut i Item) bump() {
	i.n++
	println(*i.p)
}

fn show(mut i Item) {
	println(*i.p)
}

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
	check('mut argument', fn () {
		mut m := map[string]Item{}
		show(mut m['a'])
	})
	check('method', fn () {
		mut m := map[string]Item{}
		m['a'].bump()
	})
	check('field', fn () {
		mut m := map[string]Item{}
		m['a'].n = 5
		println(m.len)
	})
	check('whole value', fn () {
		v := 7
		mut m := map[string]Item{}
		m['a'] = Item{1, &v}
		m['a'].n++
		m['a'].bump()
		show(mut m['a'])
		println(m['a'].n)
	})
	check('without references', fn () {
		mut m := map[string]Plain{}
		m['a'].n++
		mut l := map[string][]int{}
		l['q'] << 4
		mut c := map[string]int{}
		c['x'] += 3
		println('${m['a'].n} ${l} ${c}')
	})
}
