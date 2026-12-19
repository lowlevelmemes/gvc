// As with the official compiler, only a function literal called where it
// is written takes shared arguments, not a function value.
struct AA {
mut:
	b string
}

fn main() {
	shared s := AA{'3'}
	f := fn (shared x AA) {
		lock x {
			x.b += '!'
		}
	}
	f(shared s) // { dg-error "cannot use explicit shared argument" }
}
