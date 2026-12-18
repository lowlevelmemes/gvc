// Waiting on a handle of no thread is an error, as with the official
// compiler.
module main

struct Client {
mut:
	worker thread int
}

fn main() {
	c := Client{}
	println('waiting')
	println(c.worker.wait())
}

// { dg-do run }
// { dg-shouldfail "join" }
// { dg-output "waiting(\r\n|\n|\r)V panic: unable to join thread" }
