// The initialization of a C-style `for` may declare a function literal:
// its body is not the loop's.
module main

fn main() {
	base := 40
	mut i := 0
	mut values := []int{}
	for h := fn [base] (x int) int {
		return base + x
	}; i < 3; i++ {
		values << h(i)
	}
	println(values)
}

// { dg-do run }
// { dg-output-file "for-c-fn-init-1.out" }
