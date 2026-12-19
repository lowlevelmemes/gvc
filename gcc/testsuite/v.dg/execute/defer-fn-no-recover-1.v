// Without recover(), defer(fn) blocks need no run time that unwinds.
// { dg-do run }
// { dg-output-file "defer-fn-no-recover-1.out" }

fn loops(n int) {
	for i in 0 .. n {
		if i % 2 == 0 {
			defer(fn) {
				println('even')
			}
		}
	}
	println('end')
}

fn main() {
	loops(5)
	loops(0)
	println(@BACKEND)
}
