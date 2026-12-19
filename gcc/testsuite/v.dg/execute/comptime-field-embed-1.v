// { dg-do run }
// Compile-time conditions on the properties of fields, such as is_embed.
import time

interface Unmarshaler {
	unmarshal(s string) !
}

struct Inner {
	x int
}

struct Outer {
	Inner
	t time.Time
	n int
}

fn check[T]() {
	$for field in T.fields {
		$if field.is_embed {
			println('${field.name} embed')
		}
		$if field.typ is $struct {
			println('${field.name} struct')
		}
		$if field.typ !is time.Time {
			println('${field.name} not time')
		}
		$if field.typ !is Unmarshaler {
			println('${field.name} not unmarshaler')
		}
		$if field.is_embed && field.typ is $struct && field.typ !is time.Time && field.typ !is Unmarshaler {
			println('${field.name} all')
		}
	}
}

fn main() {
	check[Outer]()
}

// { dg-output-file "comptime-field-embed-1.out" }
