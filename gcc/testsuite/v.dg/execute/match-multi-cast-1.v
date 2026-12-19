// { dg-do run }
// A conversion of a sum value in a match branch of several variants
// converts the variant that it holds.
type Any = f32 | f64 | i64 | int | string | u64

fn (a Any) f64() f64 {
	match a {
		f64 { return a }
		int, i64, u64, f32 { return f64(a) }
		else { return 0.0 }
	}
}

fn (a Any) int() int {
	match a {
		int { return a }
		i64, u64, f32, f64 { return int(a) }
		else { return -1 }
	}
}

fn main() {
	vals := [Any(3), Any(i64(-4)), Any(u64(5)), Any(f32(1.5)), Any(2.25), Any('s')]
	for v in vals {
		println('${v.f64()} ${v.int()}')
	}
}

// { dg-output-file "match-multi-cast-1.out" }
