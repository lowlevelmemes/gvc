// As with the official compiler, a function literal given as an argument
// where a function of more parameters is expected may leave out the last
// ones, which it then takes and ignores.
struct Ev {
	n int
}

fn call1(cb fn (Ev) bool) bool {
	return cb(Ev{1})
}

fn call2(cb fn (Ev, int) int) int {
	return cb(Ev{2}, 7)
}

fn call3(cb fn (Ev, int, string) string) string {
	return cb(Ev{3}, 8, 'x')
}

fn main() {
	println(call1(fn () bool {
		return true
	}))
	println(call2(fn (e Ev) int {
		return e.n * 10
	}))
	k := 5
	println(call3(fn [k] (e Ev, n int) string {
		return '${e.n} ${n} ${k}'
	}))
}

// { dg-output-file "fn-lit-omit-1.out" }
