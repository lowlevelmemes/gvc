// A panic in a defer that recovered another one goes on.
// { dg-do run }
// { dg-output-file "recover-again-1.out" }

fn message(f fn ()) string {
	mut m := 'none'
	run(f, mut &m)
	return m
}

fn run(f fn (), mut m &string) {
	defer {
		if r := recover() {
			unsafe {
				*m = r
			}
		}
	}
	f()
}

fn repanic() {
	defer {
		if r := recover() {
			panic('again: ${r}')
		}
	}
	panic('first')
}

fn twice() {
	defer {
		println('outer defer ${recover() or { 'nothing' }}')
	}
	defer {
		if r := recover() {
			panic('second after ${r}')
		}
	}
	panic('first')
}

fn after() int {
	defer {
		if r := recover() {
			println('got ${r}')
		}
	}
	defer {
		recover()
		panic('late')
	}
	panic('early')
	return 4
}

fn main() {
	println(message(repanic))
	twice()
	println(after())
	println(message(fn () {
		defer {
			panic('b')
		}
		panic('a')
	}))
	println('end')
}
