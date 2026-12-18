// `$if threads` holds when the program spawns threads, as with the
// official compiler: this one does not.
fn main() {
	$if threads {
		println('threads')
	} $else {
		println('no threads')
	}
}

// { dg-do run }
// { dg-output "no threads" }
