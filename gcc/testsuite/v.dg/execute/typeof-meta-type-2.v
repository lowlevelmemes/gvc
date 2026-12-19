// As with the official compiler, types related to `typeof(expr)`, as
// `typeof(expr).payload_type`, may be written as types, and `$zero` and
// `$new` take the type of an initializer.
struct Payload {
	n int
	s string
}

fn maybe() ?Payload {
	return Payload{1, 'x'}
}

fn maybe_ptr() ?&int {
	return none
}

fn main() {
	opt := maybe()
	z := $zero([]typeof(opt).payload_type{})
	println(z.len)
	println(typeof(z).name)
	p := $new(typeof(maybe_ptr()).payload_type.pointee_type)
	println(*p)
	println(typeof(p).name)
	println($zero(map[int]typeof(opt).payload_type{}).len)
	q := $new(typeof(opt).payload_type)
	println(q.n)
}

// { dg-output-file "typeof-meta-type-2.out" }
