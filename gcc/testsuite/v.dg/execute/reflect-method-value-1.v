// { dg-do run }
// { dg-output-file "reflect-method-value-1.out" }
// obj.$method is a method bound to OBJ, whatever the variable of the loop is
// named, as V's documentation has it.

struct App {
mut:
	n int
}

fn (a App) one() int {
	return a.n + 1
}

fn (a App) two() int {
	return a.n + 2
}

fn (a App) add(x int) string {
	return 'add ${a.n + x}'
}

fn (mut a App) change() int {
	a.n += 10
	return a.n
}

fn main() {
	mut app := App{5}
	mut fs := []fn () int{}
	$for method in App.methods {
		$if method.return_type is int {
			fs << app.$method
		}
	}
	$for m in App.methods {
		$if m.return_type is string {
			f := app.$m
			println(f(4))
		} $else {
			f := app.$method
			fs << f
		}
	}
	app.n = 100
	for f in fs {
		println(f())
	}
	println(app.n)
}
