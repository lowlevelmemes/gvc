// In a compile-time loop over the fields of a struct, a format with a
// type formats the payload of an option field, or the zero value for none,
// as with the official compiler.
struct Fields {
	a int
	b ?int
	c ?int = 4
}

fn encode[T](val T) []string {
	mut out := []string{}
	$for field in T.fields {
		value := val.$(field.name)
		$if field.is_option {
			out << '${value:d}'
		} $else {
			out << value.str()
		}
	}
	return out
}

fn main() {
	println(encode(Fields{}))
}

// { dg-do run }
// { dg-output "\\\['0', '0', '4'\\\]" }
