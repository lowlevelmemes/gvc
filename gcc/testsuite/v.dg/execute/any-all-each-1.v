// { dg-do run }
// { dg-output-file "any-all-each-1.out" }

struct Counter {
mut:
	n int
}

fn is_pos(x int) bool {
	println('check ${x}')
	return x > 0
}

fn noisy(mut c Counter, x int) bool {
	c.n++
	return x > 0
}

fn main() {
	// The condition is tested for every element, also after the result
	// is known.
	mut c := &Counter{}
	r1 := [1, -2, 3, 4].all(fn [mut c] (x int) bool {
		c.n++
		return x > 0
	})
	println('${r1} ${c.n}')
	c.n = 0
	r2 := [1, -2, 3, 4].any(fn [mut c] (x int) bool {
		c.n++
		return x < 0
	})
	println('${r2} ${c.n}')
	println([1, -2, 3].all(is_pos))
	println([-1, 2, 3].any(is_pos))
	c.n = 0
	r3 := [1, -2, 3, 4].all(noisy(mut c, it))
	println('${r3} ${c.n}')
	c.n = 0
	r4 := '12x45'.bytes().all(fn [mut c] (b u8) bool {
		c.n++
		return b.is_digit()
	})
	println('${r4} ${c.n}')
	println([]int{}.all(it > 0))
	println([]int{}.any(it > 0))
}
