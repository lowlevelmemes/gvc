// As with the official compiler, an `if` that compares the name of the method
// of a reflection loop leaves out the branches for other methods, whose calls
// the method may not take.
struct App {}

struct Ctx {
mut:
	n int
}

fn (a App) none_given() int {
	return 1
}

fn (a App) one_given(n int) int {
	return n
}

fn (a App) by_ref(mut c &Ctx) int {
	c.n += 10
	return c.n
}

fn call[T](v T, verbose bool) {
	mut ctx := Ctx{}
	$for m in T.methods {
		if m.name == 'none_given' {
			println(v.$method())
		} else if m.name == 'one_given' && verbose {
			println(v.$method(4))
		} else if m.name == 'by_ref' {
			mut p := &ctx
			println(v.$method(mut p))
		}
		x := if 'none_given' != m.name { 'other' } else { v.$method().str() }
		println(x)
	}
	println(ctx.n)
}

fn main() {
	call(App{}, true)
	call(App{}, false)
}

// { dg-output-file "reflect-name-if-1.out" }
