// Anonymous union literals take the type of the union that is expected
// also as the values of the branches of ifs and matches, as with the
// official compiler.
struct Box {
mut:
	data union {
		small int
		large i64
	}
}

fn main() {
	for c in [true, false] {
		b := Box{
			data: if c {
				union { small: 5 }
			} else {
				union { large: 123456789 }
			}
		}
		if c {
			println(unsafe { b.data.small })
		} else {
			println(unsafe { b.data.large })
		}
	}
	mut d := Box{}
	k := 2
	d.data = match k {
		1 { union { small: 10 } }
		else { union { small: 11 } }
	}
	println(unsafe { d.data.small })
}

// { dg-output-file "anon-union-branch-1.out" }
