// { dg-do run }
// As with the official compiler, the variadic parameter of a generic function
// supplies functions of other parameters, too, of which the program calls those
// that fit what it was given.

type Any = f64 | int | string

struct Methods {}

fn (m Methods) text(arg string) {
	println('text ${arg}')
}

fn (m Methods) sum(a int, b int) {
	println('sum ${a + b}')
}

fn foo(i int, k int) string {
	return '${i} : ${k}'
}

fn bar(i f64, k f64, j f64) string {
	return '${i} : ${k} : ${j}'
}

fn baz(s string) string {
	return s
}

fn call[T](name string, args ...T) string {
	return match name {
		'foo' { foo(...args) }
		'bar' { bar(...args) }
		'baz' { baz(...args) }
		else { 'none' }
	}
}

fn invoke[T, R](instance T, name string, args ...R) bool {
	$for method in T.methods {
		if method.name == name {
			instance.$method(...args)
			return true
		}
	}
	return false
}

fn main() {
	println(call('foo', 10, 100))
	println(call('bar', 1.1, 1.2, 1.3))
	println(call('baz', 'test'))
	println(call('foo', '7', '8'))
	println(call[Any]('other', 10, 1.2))
	m := Methods{}
	println(invoke(m, 'sum', 1, 100))
	println(invoke(m, 'text', 'foo'))
	println(invoke(m, 'sum', '3', '4'))
	println(invoke(m, 'none', 1))
}

// { dg-output-file "spread-pack-1.out" }
