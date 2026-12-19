// { dg-do run }
// { dg-output-file "index-cast-1.out" }
// A cast indexes an array in a condition, and a literal of a type stands for
// the type as a type argument.

fn name[T](s string) string {
	return s + T.name
}

fn main() {
	mut seen := [256]bool{}
	b := u8(3)
	if seen[int(b)] {
		println('early')
	}
	seen[int(b)] = true
	if seen[int(b)] {
		println('seen')
	}
	println(name[[]string{}]('a '))
	println(name[map[string]int{}]('b '))
	println(name[[]int{len: 3}]('c '))
	println(name[[]string]('d '))
}
