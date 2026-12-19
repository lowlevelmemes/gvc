// As with the official compiler, only a function literal given as an
// argument may leave out parameters.
struct Ev {}

fn call1(cb fn (Ev) bool) bool {
	return cb(Ev{})
}

struct Hh {
	cb fn (Ev, int) int = unsafe { nil }
}

fn main() {
	f := fn () bool {
		return true
	}
	println(call1(f)) // { dg-error "cannot use" }
	h := Hh{
		cb: fn (e Ev) int { // { dg-error "cannot use" }
			return 3
		}
	}
	println(h.cb(Ev{}, 1))
}
