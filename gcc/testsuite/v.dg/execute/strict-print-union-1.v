// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// All members of unions print, but for interfaces that they do not hold.
interface Any {}

union U {
	i i64
	f f64
	b [4]u8
	a Any
}

struct H {
	u U
}

fn main() {
	u := U{
		i: 5
	}
	println(u)
	println([U{
		f: 2.0
	}])
	println(H{
		u: U{
			b: [u8(1), 2, 3, 4]!
		}
	})
}

// { dg-output-file "strict-print-union-1.out" }
