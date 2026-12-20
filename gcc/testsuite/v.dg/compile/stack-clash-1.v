// { dg-do compile { target x86_64-*-* } }
// { dg-options "-O2" }
// A frame larger than the guard page of the stack is probed page by page.

fn sum(n int) int {
	mut a := [100000]int{}
	a[n] = n
	mut t := 0
	for x in a {
		t += x
	}
	return t
}

fn main() {
	println(sum(3))
}

// { dg-final { scan-assembler "or\[bq\]\[ \t\]+.0, .*%rsp" } }
