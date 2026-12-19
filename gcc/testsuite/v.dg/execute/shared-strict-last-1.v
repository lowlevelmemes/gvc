// In the strictly conforming mode the last statement of a block locks the
// shared array that it appends to or counts in by itself, as others do.
fn main() {
	shared a := []int{}
	lock {
		a << 1
		a << 2
	}
	if a.len == 2 {
		a << 3
	}
	match a.len {
		3 { a[0]++ }
		else { a << 9 }
	}
	rlock a {
		println(a)
	}
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "shared-strict-last-1.out" }
