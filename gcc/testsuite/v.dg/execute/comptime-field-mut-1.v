// { dg-do run }
// Fields named at compile time are writable through a mutable value,
// whatever their own mutability, as in generic decoders.
struct P {
	a []int
	b []int
	c ?int
}

fn fill(mut a []int, n int) {
	a << n
}

fn decode[T]() T {
	mut result := T{}
	mut n := 0
	$for field in T.fields {
		n++
		$if field.typ is $option {
			result.$(field.name) = n * 10
		} $else {
			result.$(field.name) = [n]
			fill(mut result.$(field.name), n + 100)
		}
	}
	return result
}

fn main() {
	p := decode[P]()
	println(p.a)
	println(p.b)
	println(p.c or { 0 })
}

// { dg-output-file "comptime-field-mut-1.out" }
