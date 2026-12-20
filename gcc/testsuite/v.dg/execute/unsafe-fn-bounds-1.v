// { dg-do run }
// { dg-output-file "unsafe-fn-bounds-1.out" }
// Indexes are checked in the body of an @[unsafe] function too.

@[unsafe]
fn get(a []int, f [2]int, s string, i int) {
	defer {
		if msg := recover() {
			println(msg)
		}
	}
	match i {
		3 { println(a[i]) }
		4 { println(f[i]) }
		5 { println(s[i]) }
		else { println(a[..i]) }
	}
}

fn main() {
	for i in 3 .. 7 {
		unsafe { get([1, 2], [1, 2]!, 'ab', i) }
	}
}
