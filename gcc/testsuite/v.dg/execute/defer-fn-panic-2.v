// A defer(fn) block that panics still runs as often as it is registered.
// { dg-do run }
// { dg-output-file "defer-fn-panic-2.out" }

fn on_return(mut log []int) {
	defer {
		recover()
	}
	for _ in 0 .. 3 {
		defer(fn) {
			log << 1
			if log.len == 1 {
				panic('cleanup')
			}
		}
	}
}

fn unwinding(mut log []string) {
	defer {
		if r := recover() {
			log << 'recovered ${r}'
		}
	}
	for _ in 0 .. 3 {
		defer(fn) {
			log << 'cleanup'
			if log.len == 1 {
				panic('in cleanup')
			}
		}
	}
	panic('body')
}

fn recovers(mut log []string) int {
	for _ in 0 .. 3 {
		defer(fn) {
			log << 'run: ' + (recover() or { 'none' })
		}
	}
	panic('p')
	return 1
}

fn main() {
	mut a := []int{}
	on_return(mut a)
	println(a)
	mut b := []string{}
	unwinding(mut b)
	println(b)
	mut c := []string{}
	println(recovers(mut c))
	println(c)
}
