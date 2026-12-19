// { dg-do run }
// References to the fixed arrays of an array stay valid after it is freed.
struct Holder {
	values [2]int
}

fn keep(values &[]int) &[]int {
	return values
}

fn rows() &[]int {
	mut a := [[1, 2]!, [3, 4]!]
	k := keep(a[1])
	a[1][0]++
	unsafe { a.free() }
	return k
}

fn holders() []&[]int {
	mut a := [[Holder{[5, 6]!}, Holder{[7, 8]!}]]
	k := [keep(a[0].first().values), keep(a[0].last().values)]
	unsafe {
		a[0].free()
		a.free()
	}
	return k
}

fn churn() int {
	mut n := 0
	for i in 0 .. 1000 {
		x := [i, i, i, i]
		n += x[3]
	}
	return n
}

fn main() {
	r := rows()
	h := holders()
	println(churn())
	println(unsafe { *r })
	println('${unsafe { *h[0] }} ${unsafe { *h[1] }}')
}

// { dg-output-file "array-free-fixed-1.out" }
