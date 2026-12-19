// As with the official compiler, a field of a reflection loop,
// `obj.$(field.name)?`, propagates out of any function, panicking where
// it is none and there is no option to propagate to.
struct Ab {
	a ?int
	b ?string
}

fn get[T](v T) string {
	mut r := ''
	$for f in T.fields {
		$if f.typ is ?int {
			r += v.$(f.name)?.str()
		} $else $if f.typ is ?string {
			r += v.$(f.name)?
		}
	}
	return r
}

fn main() {
	println(get(Ab{ a: 5, b: 'x' }))
	println(get(Ab{ b: 'y' }))
}

// { dg-do run }
// { dg-shouldfail "none field" }
// { dg-output "5x(\r\n|\n|\r)V panic: option not set \\(\\)" }
