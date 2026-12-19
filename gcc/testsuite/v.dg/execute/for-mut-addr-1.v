// { dg-do run }
// Fixed arrays, also what calls give, live on the heap where a loop that
// changes their elements takes the address of one.
fn vals() [2]u64 {
	return [u64(177), 178]!
}

fn fill(mut out []&u64) {
	mut first := [u64(161), 162]!
	for mut item in first {
		out << &item
		item += 10
	}
	mut third := [u64(165), 166]!
	mut delayed := unsafe { &u64(nil) }
	for mut item in third {
		delayed = &item
		item += 10
	}
	out << delayed
	mut fourth := [u64(167), 168, 169]!
	for mut item in fourth[1..] {
		out << &item
		item += 10
	}
	println(fourth)
	for mut item in vals() {
		out << &item
		item += 10
	}
}

fn clobber(n int) int {
	mut a := [64]int{}
	for i in 0 .. 64 {
		a[i] = n + i
	}
	return a[n % 64]
}

fn main() {
	mut out := []&u64{}
	fill(mut out)
	println(clobber(3))
	println(out.map(*it))
}

// { dg-output-file "for-mut-addr-1.out" }
