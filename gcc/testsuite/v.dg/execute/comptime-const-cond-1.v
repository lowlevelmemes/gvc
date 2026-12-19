// A constant whose value is a condition known at compile time, as of the
// string methods of a constant string, is that condition in `$if`, as
// with the official compiler.
const static_route = 'GET /users/:id/posts'.all_after(' ').trim_left('/')
const static_yes = static_route.starts_with('users/')

fn main() {
	path := static_route
	name := path.all_before('/').to_lower()
	flag := name.starts_with('users')
	$if flag {
		println('flag')
	}
	$if static_yes {
		println('yes')
	}
	other()
	$if name == 'users' {
		println('name')
	}
}

const static_no = static_route.ends_with('users')

fn other() {
	$if static_no {
		println('no?')
	} $else {
		println('not no')
	}
}

// { dg-output-file "comptime-const-cond-1.out" }
