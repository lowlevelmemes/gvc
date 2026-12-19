// `$for` over the methods of an alias has those of the type that it names.
// { dg-do run }
// { dg-output-file "alias-methods-1.out" }

struct App {}

type AliasApp = App
type Twice = AliasApp
fn (app AliasApp) alias_method() int {
	return 1
}

fn (app App) parent_method() int {
	return 2
}

fn (app App) both() int {
	return 3
}

fn (app AliasApp) both() int {
	return 4
}

fn (app Twice) twice() int { return 5 }

fn list[T]() []string {
	mut names := []string{}
	$for method in T.methods {
		names << method.name
	}
	return names
}

fn main() {
	println(list[App]())
	println(list[AliasApp]())
	println(list[Twice]())
	a := AliasApp(App{})
	$for m in AliasApp.methods {
		println(m.name)
		println(a.$m())
	}
}
