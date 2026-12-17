// The methods of arrays and maps that add elements only where there is
// room for them, and those that take elements from the start, as the
// official builtin module has them.
module main

fn main() {
	mut a := []int{cap: 3}
	println('${a.try_push(1)} ${a.try_push(2)} ${a.try_insert(0, 0)} ${a.try_push(3)} ${a.try_insert(1, 9)} ${a}')
	mut b := []string{cap: 4}
	b << 'x'
	println('${b.try_insert(2, 'y')} ${b.try_insert(1, 'y')} ${b.try_insert(-1, 'z')} ${b}')
	mut s := [1, 2, 3, 4, 5]
	mut sl := unsafe { s[1..3] }
	println('${sl.try_push(7)} ${sl}')
	println(s.pop_left())
	println(s)
	s.drop(2)
	println(s)
	s.drop(10)
	println('${s} ${s.len}')
	mut e := []int{}
	e.ensure_cap(100)
	println('${e.len} ${e.cap >= 100}')
	mut m := map[string]int{}
	println(m.try_put('a', 1))
	m.reserve(100)
	println('${m.try_put('a', 1)} ${m.try_put('a', 2)} ${m.try_put('b', 3)} ${m}')
	mut q := ['a', 'b']
	println(q.pop_left() + q.pop_left())
}

// { dg-do run }
// { dg-output-file "array-map-try-1.out" }
