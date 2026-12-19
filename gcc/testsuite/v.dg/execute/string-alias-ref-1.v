// As with the official compiler, `&SS('hi')` of a string under an alias
// of string is a reference to a copy of it.
type SS = string

struct ST {
	data &SS
}

fn main() {
	val := ST{
		data: &SS('hi')
	}
	println(*val.data)
	println('${val.data}' == ptr_str(val.data))
}

// { dg-output-file "string-alias-ref-1.out" }
