// As with the official compiler, the value of an enum's field may name the
// earlier fields of the enum, as `.name`.
const first = 100

@[_allow_multiple_values]
enum Offset {
	start = first
	same  = .start
	plus  = .start + 2
	next
	twice = int(Offset.plus) * 2
}

fn main() {
	println(int(Offset.start))
	println(int(Offset.same))
	println(int(Offset.plus))
	println(int(Offset.next))
	println(int(Offset.twice))
}

// { dg-output-file "enum-self-ref-1.out" }
