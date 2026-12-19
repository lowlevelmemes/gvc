// `T.$method` in a `$for` over the methods of T is the method as a value
// that takes the receiver first, as `T.name` is.
struct App {
mut:
	base int
}

fn (app &App) one(x int) int {
	return app.base + x
}

fn (mut app App) add(x int) int {
	app.base += x
	return app.base
}

fn read[T](app &T) int {
	mut result := 0
	$for method in T.methods {
		$if method.name == 'one' {
			f := T.$method
			result = f(app, 2)
		}
	}
	return result
}

fn write[T](mut app T) int {
	mut result := 0
	$for method in T.methods {
		$if method.name == 'add' {
			f := T.$method
			result = f(mut app, 3)
		}
	}
	return result
}

fn main() {
	mut app := App{
		base: 10
	}
	println(read[App](&app))
	println(write[App](mut app))
	println(app.base)
}

// { dg-output-file "unbound-reflect-1.out" }
