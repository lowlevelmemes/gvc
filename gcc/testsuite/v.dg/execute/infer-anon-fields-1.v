// { dg-do run }
// The fields given for a type parameter make an anonymous struct of it, as with
// the official compiler.

fn query[T](config T) (int, string) {
	mut a := 0
	mut b := ''
	$for field in T.fields {
		$if field.typ is int {
			a = config.$(field.name)
		} $else $if field.typ is string {
			b = config.$(field.name)
		}
	}
	return a, b
}

fn main() {
	a, b := query(a: 1, b: 'hello')
	println('${a} ${b}')
	c, d := query(text: 'x')
	println('${c} ${d}')
}

// { dg-output-file "infer-anon-fields-1.out" }
