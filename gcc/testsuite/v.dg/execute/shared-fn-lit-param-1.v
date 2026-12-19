// As with the official compiler, a function literal may take a shared
// parameter, which is the shared block of the argument, locked by its lock
// blocks as a shared variable is.
struct AA {
mut:
	b string
}

fn read_value(shared s AA) string {
	return rlock s {
		s.b
	}
}

fn main() {
	shared s := AA{'3'}
	done := chan string{cap: 1}
	t := spawn fn (shared s AA, done chan string) {
		lock s {
			s.b = '5'
		}
		verifier := spawn read_value(shared s)
		done <- verifier.wait()
	}(shared s, done)
	t.wait()
	println(<-done)
	println(rlock s {
		s.b
	})
	fn (shared x AA) {
		lock x {
			x.b += '!'
		}
	}(shared s)
	println(rlock s {
		s.b
	})
}

// { dg-output-file "shared-fn-lit-param-1.out" }
