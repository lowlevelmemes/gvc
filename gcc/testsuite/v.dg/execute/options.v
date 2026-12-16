struct User {
	id   int
	name string
}

struct Repo {
	users []User
}

fn (r Repo) find_user_by_id(id int) !User {
	for user in r.users {
		if user.id == id {
			return user
		}
	}
	return error('User ${id} not found')
}

fn (r Repo) find_user_by_id2(id int) ?User {
	for user in r.users {
		if user.id == id {
			return user
		}
	}
	return none
}

fn do_something(s string) !string {
	if s == 'foo' {
		return 'foo'
	}
	return error('invalid string')
}

fn multi_return(v int) !(int, int) {
	if v < 0 {
		return error('must be positive')
	}
	return v, v * v
}

struct PathError {
	Error
	path string
}

fn (err PathError) msg() string {
	return 'Failed to open path: ${err.path}'
}

fn try_open(path string) ! {
	if path == '' {
		return
	}
	return PathError{
		path: path
	}
}

fn propagate(id int) !string {
	repo := Repo{
		users: [User{1, 'Andrew'}]
	}
	u := repo.find_user_by_id(id)!
	return u.name
}

fn opt_prop(id int) ?string {
	repo := Repo{
		users: [User{1, 'Andrew'}]
	}
	u := repo.find_user_by_id2(id)?
	return u.name
}

fn res_void(fail bool) ! {
	if fail {
		return error_with_code('bad', 42)
	}
}

fn main() {
	repo := Repo{
		users: [User{1, 'Andrew'}, User{2, 'Bob'}, User{10, 'Charles'}]
	}
	user := repo.find_user_by_id(10) or {
		println(err)
		return
	}
	println(user.id)
	println(user.name)
	user2 := repo.find_user_by_id(7) or {
		println(err)
		User{}
	}
	println(user2.id)
	u3 := repo.find_user_by_id2(10) or { return }
	println(u3.name)
	a := do_something('foo') or { 'default' }
	b := do_something('bar') or { 'default' }
	println(a)
	println(b)
	if u := repo.find_user_by_id(2) {
		println(u.name)
	}
	if u := repo.find_user_by_id(5) {
		println(u.name)
	} else {
		println('error: ${err}')
	}
	x, y := multi_return(3) or { 0, 0 }
	println('${x} ${y}')
	try_open('/tmp') or { println(err) }
	try_open('') or { println('not reached') }
	println(propagate(1) or { 'none' })
	println(propagate(2) or { 'err: ${err}' })
	println(opt_prop(1) or { 'none' })
	println(opt_prop(3) or { 'none' })
	res_void(true) or { println('${err.msg()} ${err.code()}') }
	res_void(false) or { println('unreachable') }
	my_optional_int := ?int(none)
	println(my_optional_int == none)
	mut oi := ?int(5)
	println(oi)
	oi = none
	println(oi)
	if v := oi {
		println(v)
	} else {
		println('was none')
	}
}

// { dg-do run }
// { dg-output-file "options.out" }
