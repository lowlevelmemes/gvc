// { dg-do run }
// As with the official compiler, `mut obj.$(field.name)?` gives an option that
// is none a value, which the callee changes, where the function has no none to
// return.

struct Opt {
mut:
	v ?int
	s ?string
	n int
}

fn set[T](mut value T) {
	$if T is int {
		value += 42
	}
	$if T is string {
		value += 'x'
	}
}

fn fill[T](mut r T) {
	$for field in T.fields {
		$if field.typ is $option {
			set(mut r.$(field.name)?)
		}
	}
}

fn try_fill[T](mut r T) ?int {
	$for field in T.fields {
		$if field.typ is $option {
			set(mut r.$(field.name)?)
		}
	}
	return 1
}

fn main() {
	mut o := Opt{}
	println(try_fill(mut o))
	println(o)
	fill(mut o)
	println(o)
	println(try_fill(mut o))
	println(o)
}

// { dg-output-file "reflect-option-mut-1.out" }
