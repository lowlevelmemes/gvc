// The argument of an attribute that `$for` iterates is a string known at
// compile time, as its name is, as with the official compiler.
@[table: 'users']
struct User {
	id int
}

fn main() {
	mut args := []string{}
	$for attr in User.attributes {
		$if attr.arg == 'users' {
			args << 'eq'
		}
		$if attr.arg.ends_with('ers') {
			args << attr.arg
		}
		$if attr.name.starts_with('tab') {
			args << attr.name
		}
	}
	println(args)
}

// { dg-output-file "comptime-attr-arg-1.out" }
