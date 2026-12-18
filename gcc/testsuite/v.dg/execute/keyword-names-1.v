// { dg-output-file "keyword-names-1.out" }
// Functions named `lock`, called right before `(` or `[`, and variables
// named `type`.
fn lock[T](t T) T {
	return t
}

fn info(type int) int {
	return type + 1
}

fn main() {
	println(lock(22))
	println(lock[string]('hello'))
	for type in [1, 2] {
		println(type)
	}
	type := 33
	println(info(type))
	shared s := []int{}
	lock s {
		s << 5
	}
	rlock s {
		println(s)
	}
}
