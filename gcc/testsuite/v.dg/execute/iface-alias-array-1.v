// { dg-do run }
// { dg-output-file "iface-alias-array-1.out" }

interface Box {}

type Number = int

fn check(value Box) {
	// An interface holding an array of an alias holds one of the type
	// that it names, and the other way round.
	println(value is []Number)
	println(value is []int)
	println(value is [2]int)
	println(value !is []string)
	match value {
		[]int {
			println(value[0])
		}
		else {
			println('else')
		}
	}
	if value is []Number {
		println(value.len)
	}
}

fn main() {
	check(Box([Number(3)]))
	check(Box([4, 5]))
	check(Box([Number(6), 7]!))
	m := Box({
		'a': Number(1)
	})
	println(m is map[string]int)
}
