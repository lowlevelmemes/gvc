// { dg-do compile }
// Lock blocks are not nested, as the official compiler has it: threads that
// lock in different orders wait for each other.

fn main() {
	shared a := [1]
	shared b := [1]
	lock a {
		lock b { // { dg-error "nested 'lock' and 'rlock' blocks are not allowed" }
			b << 1
		}
		f := fn [shared b] () {
			rlock b { // { dg-error "nested 'lock' and 'rlock' blocks are not allowed" }
				println(b)
			}
		}
		f()
	}
	lock a; rlock b {
		a << b
	}
	lock a {
		a << 1
	}
}
