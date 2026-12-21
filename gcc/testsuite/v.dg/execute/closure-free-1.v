// A closure that a local holds and only calls is released when its block
// ends, as with the official compiler: making closures in a loop does not
// keep what each of them captured.
// { dg-do run }
// { dg-output-file "closure-free-1.out" }

fn main() {
	mut keep := 0
	for round in 0 .. 300000 {
		a := [round, round + 1, round + 2, round + 3]
		f := fn [a] () int {
			return a[1]
		}
		keep += f()
	}
	gc_collect()
	u := gc_heap_usage()
	println(u.heap_size < 16 * 1024 * 1024)
	println(keep)
}
