// As with the official V compiler, the type of a method in a $for over the
// methods of a type is that of a function of its parameters, but for its
// receiver, and m.args[i].typ that of its parameter i.
struct App {}

fn (mut app App) one() {}

fn (mut app App) two() int {
	return 0
}

fn (mut app App) three(s string) string {
	return s
}

fn main() {
	$for m in App.methods {
		$if m.typ is fn (string) string {
			println('${m.name} takes and returns a string')
		}
		$if m.typ is fn () {
			println('${m.name} is void')
		}
		$if m.args[0].typ is string {
			println('${m.name} takes a string first')
		}
		$if m.return_type is int {
			println('${m.name} returns an int')
		}
	}
}

// { dg-do run }
// { dg-output-file "comptime-method-type-1.out" }
