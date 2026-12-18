// `$if threads` holds when the program spawns threads, as with the
// official compiler: this one does.
fn work() int {
	return 3
}

fn main() {
	$if threads {
		println('threads')
	} $else {
		println('no threads')
	}
	t := spawn work()
	println(t.wait())
}

// { dg-do run }
// { dg-output "threads(\r\n|\n|\r)3" }
