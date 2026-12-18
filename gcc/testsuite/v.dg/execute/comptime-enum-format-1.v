// As with the official compiler, the values of a compile-time loop over
// an enum take the letters of the formats of their numbers.
enum Nums {
	one = 1
	two = 2
	ten = 10
}

fn main() {
	$for n in Nums.values {
		println('${n.name} ${n.value} ${n.value:d} | ${n.value:o} ${n.value:x} ${n.value:X} ${n.value:b} ${n.value:s}')
	}
}

// { dg-do run }
// { dg-output "one one 1 \\| 1 1 1 1 one(\r\n|\n|\r)two two 2 \\| 2 2 2 10 two(\r\n|\n|\r)ten ten 10 \\| 12 a A 1010 ten" }
