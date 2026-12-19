// { dg-do run }
// Comparisons of a sum value in a match branch of several variants
// compare the variant that it holds.
type Any = bool | f32 | f64 | i64 | int | string | u64

fn (a Any) u64() u64 {
	match a {
		u64 { return a }
		int, i64 { return if a >= 0 { u64(a) } else { u64(0) } }
		f32, f64, bool { return u64(a) }
		else { return 0 }
	}
}

fn (a Any) small() bool {
	match a {
		int, i64, f64 { return 10 > a && a != 7 }
		else { return false }
	}
}

fn main() {
	vals := [Any(3), Any(i64(-4)), Any(u64(5)), Any(f32(1.5)), Any(2.25), Any(true),
		Any('s'), Any(7), Any(i64(12))]
	for v in vals {
		println('${v.u64()} ${v.small()}')
	}
}

// { dg-output-file "match-multi-compare-1.out" }
