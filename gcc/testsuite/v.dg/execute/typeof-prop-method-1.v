// The properties of typeof(x) and typeof[T]() are values that methods
// take, as `typeof[int]().idx.str()`, as with the official compiler.
struct Ab {
	a int
}

fn main() {
	println(typeof[int]().idx)
	println(typeof[int]().idx.str())
	println(typeof[[]Ab]().idx > 0)
	println(typeof[[]Ab]().idx.str() == typeof[[]Ab]().idx.str())
	println(typeof[string]().idx == typeof[map[string]int]().key_type)
	println(typeof[int]().name)
	x := 5
	println(typeof(x).idx)
	println(typeof(x).name.len)
}

// { dg-output-file "typeof-prop-method-1.out" }
