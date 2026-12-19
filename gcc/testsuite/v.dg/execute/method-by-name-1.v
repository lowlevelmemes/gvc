// The methods that `$for` binds are taken as values by name.
// { dg-do run }
// { dg-output-file "method-by-name-1.out" }

struct App {
	a int = 4
	b string = 'x'
}

fn (a App) one() int { return a.a }

fn (a App) two() int { return a.a * 2 }

fn main() {
	app := App{}
	$for m in App.methods {
		f := app.$(m.name)
		println('${m.name} ${f()}')
		g := app.$(m)
		println(g())
	}
	$for f in App.fields {
		println(app.$(f.name))
	}
}
