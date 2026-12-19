// As with the official compiler, a reflected call passes the struct that its
// `mut` argument embeds to a method that takes it, which `a.bump(mut c)` does
// not.
struct Base {
mut:
	n int
}

struct Middle {
	Base
}

struct Ctx {
	Middle
	tag string
}

struct App {}

fn (a App) bump(mut b Base) {
	b.n += 2
}

fn dispatch[A, X](a A, mut ctx X) {
	$for m in A.methods {
		a.$method(mut ctx)
	}
}

fn main() {
	mut c := Ctx{
		tag: 'x'
	}
	$for m in App.methods {
		App{}.$method(mut c)
	}
	dispatch(App{}, mut c)
	println('${c.n} ${c.tag}')
}

// { dg-output-file "reflect-embed-mut-1.out" }
