// As with the official compiler, in a match branch of several variants of
// a sum, the value prints as the variant that it holds.
type Bug = i64 | u64 | string

struct S {
	b Bug
}

fn main() {
	f1 := Bug(i64(-17))
	match f1 {
		u64, i64 {
			println(f1)
			println(f1.str())
			println('${f1}')
			dump(f1)
			println(typeof(f1).name)
		}
		string {}
	}
	s := S{Bug(u64(3))}
	match s.b {
		u64, i64 {
			println(s.b)
			println('[${s.b:5}]')
		}
		else {}
	}
	w := Bug('word')
	match w {
		string, u64 {
			println(w)
			println('${w}')
		}
		else {}
	}
	println(f1)
}

// { dg-do run }
// { dg-output-file "sum-multi-print-1.out" }
