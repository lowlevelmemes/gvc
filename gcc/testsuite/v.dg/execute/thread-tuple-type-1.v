// { dg-output-file "thread-tuple-type-1.out" }
// Threads of functions that return several values, as field types.
struct Jobs {
mut:
	pair thread (int, string)
}

fn two() (int, string) {
	return 1, 'a'
}

fn main() {
	mut j := Jobs{
		pair: spawn two()
	}
	n, s := j.pair.wait()
	println('${n} ${s}')
}
