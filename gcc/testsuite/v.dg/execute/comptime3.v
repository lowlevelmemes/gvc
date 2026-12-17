struct User {
	name string
	age  int
	tags []string @[json: 'labels']
}

fn (u User) greet() string {
	return 'hi ${u.name}'
}

fn (u User) years() int {
	return u.age
}

enum Color {
	red   @[RED] // { dg-warning "unknown attribute 'RED'" }
	blue  @[BLUE] // { dg-warning "unknown attribute 'BLUE'" }
}

type MySum = int | string

@[COLOR] // { dg-warning "unknown attribute 'COLOR'" }
struct Foo {
	a int
}

fn show[T](x T) string {
	$if T is $int {
		return 'int-like ${x}'
	} $else $if T is string {
		return 'string ${x}'
	} $else {
		return 'other'
	}
}

fn fibonacci(n int) int {
	if n < 2 {
		return n
	}
	return fibonacci(n - 1) + fibonacci(n - 2)
}

const answer = $comptime(fibonacci(12))

fn main() {
	$for field in User.fields {
		$if field.typ is string {
			println('${field.name} is of type string')
		} $else {
			println('${field.name}: ${field.attrs}')
		}
	}
	u := User{'ann', 30, []}
	$for m in User.methods {
		$if m.return_type is int {
			print('${m.name} returns int: ')
			println(u.$method())
		} $else $if m.return_type is string {
			print('${m.name} returns string: ')
			println(u.$method())
		}
	}
	$for e in Color.values {
		println('${e.name} ${e.attrs}')
	}
	$for v in MySum.variants {
		$if v.typ is int {
			println('has int type')
		} $else $if v.typ is string {
			println('has string type')
		}
	}
	println(show(5))
	println(show(u8(3)))
	println(show('x'))
	println(show(1.5))
	println(answer)
	println(sizeof(User) > 0)
	$for f in User.fields {
		$if f.name.starts_with('a') {
			println('starts with a: ${f.name}')
		}
	}
	println(typeof(u).name)
	println(typeof[int]().name)
}

// { dg-do run }
// { dg-output-file "comptime3.out" }
