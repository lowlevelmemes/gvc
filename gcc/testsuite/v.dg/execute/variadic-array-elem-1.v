// { dg-output-file "variadic-array-elem-1.out" }
// Variadic parameters of arrays, and of type parameters given arrays.
struct Receiver {}

fn (r Receiver) show[T](args ...T) string {
	return '${typeof(args).name} ${args}'
}

fn collect[T](values ...T) []T {
	return values
}

fn lines(groups ...[]string) int {
	mut n := 0
	for g in groups {
		n += g.len
	}
	return n
}

fn count(a ...int) string {
	return '${typeof(a).name} ${a.len}'
}

fn main() {
	ints := [2, 1]
	println(Receiver{}.show(ints))
	println(Receiver{}.show(...ints))
	println(collect([1, 2]))
	println(collect(...[1, 2]))
	println(collect(1, 2))
	println(collect([1], [2, 3]))
	println(lines(['a', 'b'], ['c']))
	println(lines(...[['a'], ['b', 'c', 'd']]))
	println(count(1, 2, 3))
}
