// The err of a nested or block is its own, not narrowed as the err of the
// block around it is, as with the official compiler.
struct ErrA {
	Error
}

struct ErrB {
	Error
}

fn fail_a() ! {
	return ErrA{}
}

fn fail_b() ! {
	return ErrB{}
}

fn main() {
	fail_a() or {
		if err is ErrA {
			fail_b() or {
				println(err is ErrB)
			}
			println(err is ErrA)
		}
	}
}

// { dg-do run }
// { dg-output "true(\r\n|\n|\r)true" }
