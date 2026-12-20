// Sizes that overflow are panics, rather than blocks smaller than the array,
// the string, the map or the channel believes to have.
// { dg-do run }
// { dg-output-file "size-overflow-1.out" }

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
	big := 1 << 61
	check('len', fn [big] () {
		a := []int{len: big}
		println(a.len)
	})
	check('cap', fn [big] () {
		a := []int{cap: big}
		println(a.cap)
	})
	check('negative', fn [big] () {
		a := []int{len: -big}
		println(a.len)
	})
	check('repeat', fn [big] () {
		a := [1, 2, 3].repeat(big)
		println(a.len)
	})
	check('string repeat', fn [big] () {
		s := 'abcdefgh'.repeat(big)
		println(s.len)
	})
	check('chan', fn [big] () {
		c := chan int{cap: big}
		println(c.cap)
	})
	check('reserve', fn [big] () {
		mut m := map[int]int{}
		m.reserve(big)
		println(m.len)
	})
	check('delete_many', fn () {
		mut a := [1, 2, 3]
		a.delete_many(1, max_int)
		println(a)
	})
}
