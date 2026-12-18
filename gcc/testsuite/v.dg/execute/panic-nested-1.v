// A panic in a defer that runs for an earlier panic aborts it; when
// nothing recovers the newer one, the report shows both, as with the
// official compiler.
module main

fn cleanup() {
	defer {
		if msg := recover() {
			println('not reached: ${msg}')
		}
	}
}

fn work() {
	defer {
		println('cleanup starts')
		panic('second')
	}
	panic('first')
}

fn main() {
	cleanup()
	work()
}

// { dg-do run }
// { dg-shouldfail "panic" }
// { dg-output "cleanup starts(\r\n|\n|\r)V panic: first(\r\n|\n|\r)\tpanic: second(\r\n|\n|\r)" }
