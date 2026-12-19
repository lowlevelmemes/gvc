// An `or` block after a reflected method call is for the methods that
// return results, and nothing for the others.
struct App {}

fn (app App) fails() ! {
	return error('failed')
}

fn (app App) plain() {
	println('plain')
}

fn (app App) also_fails() !int {
	return error('also')
}

fn main() {
	app := App{}
	mut got := []string{}
	$for method in App.methods {
		app.$method() or { got << '${method.name}: ${err}' }
	}
	println(got)
}

// { dg-output-file "reflect-call-or-1.out" }
