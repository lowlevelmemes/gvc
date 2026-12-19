// { dg-do run }
// As with the official compiler, the parameters of a function type are those
// of the first function of the program that has it, or of a literal, and an
// alias of one has none.

fn other(x int, y string) {
}

fn demo(a int, b string) {
}

fn one(zz string) {
}

type Cb = fn (first int, second string)

fn g[T](cb T) string {
	mut s := ''
	$if T is $function {
		$for param in T.params {
			s += '${param.name} ${param.typ} '
		}
	}
	return s
}

fn h[T]() string {
	mut s := 'h'
	$for param in T.params {
		s += ' ${param.name}'
	}
	return s
}

fn main() {
	println(g(demo))
	println(g(other))
	println(g(one))
	println(g(fn (kk u8) {}))
	println(g(Cb(demo)))
	println(h[Cb]())
	println(h[fn (u int, w string)]())
	println(h[fn (int, string, int)]())
	mut params := []FunctionParam{}
	$for param in one.params {
		params << param
	}
	println(params.len)
}

// { dg-output-file "fn-type-params-1.out" }
