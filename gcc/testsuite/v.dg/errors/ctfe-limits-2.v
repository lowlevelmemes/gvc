// The time limit also holds for the constants that a request needs.
// { dg-do compile }
// { dg-options "-fv-ctfe-time-limit=1" }

fn endless() int {
	mut i := 0
	for {
		i++
		if i < 0 {
			break
		}
	}
	return i
}

const a = endless()
const b = $comptime(a + 1) // { dg-error "compile-time evaluation failed" "" { target *-*-* } 0 }

fn main() {
	println(b)
}
