// { dg-do run }
// a.equals(b) of arrays is a == b.

fn main() {
	a := [1, 2]
	println(a.equals([1, 2]))
	println([['a']].equals([['a']]))
	println([1].equals([]int{}))
	println([1.0].equals([2.0]))
	mut b := [1, 2]
	println(b.equals(a))
}

// { dg-output-file "array-equals-1.out" }
