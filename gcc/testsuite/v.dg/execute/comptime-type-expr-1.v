// Compile-time type expressions: typeof(x), generic parameters and the
// types of reflected fields, with their related types, as in
// typeof(x).payload_type.pointee_type, in $zero and $new and as indices.
module main

struct Box {
	n int
}

type ExampleSum = int | string | Box

struct Opts {
mut:
	a ?int
	b ?string
}

fn maybe() ?Box {
	return Box{3}
}

fn maybe_ptr() ?&int {
	return none
}

fn idxs[T]() []int {
	return T.variant_types
}

fn ptee[T](x T) int {
	return typeof(x).pointee_type
}

fn mk[T]() T {
	$if T.indirections == 1 {
		return $new(T.pointee_type)
	} $else {
		return $zero(T)
	}
}

fn zp[T](x ?T) T {
	return $zero(typeof(x).payload_type)
}

fn fill[T](mut x T) {
	$for field in T.fields {
		$if field.typ is $option {
			v := $zero(field.typ.payload_type)
			x.$(field.name) = v
		}
	}
}

fn main() {
	o := maybe()
	println(typeof(o).payload_type == typeof[Box]().idx)
	v := 5
	println(ptee(&v) == typeof[int]().idx)
	println(idxs[ExampleSum]() == [typeof[int]().idx, typeof[string]().idx,
		typeof[Box]().idx])
	println(typeof[ExampleSum]().variant_types == idxs[ExampleSum]())
	println(typeof[map[string]int]().key_type == typeof[string]().idx)
	println(typeof(maybe_ptr()).pointee_type == typeof[int]().idx)
	println(typeof(maybe_ptr()).payload_type == typeof[&int]().idx)
	println(typeof(maybe_ptr()).payload_type.pointee_type == typeof[int]().idx)
	p := mk[&Box]()
	println(*p)
	println(mk[int]())
	println(zp[int](none))
	println(zp[string](none) == '')
	println($zero(typeof(o).payload_type))
	n := $new(typeof(maybe_ptr()).payload_type.pointee_type)
	println(*n)
	mut x := Opts{}
	fill(mut x)
	println(x)
}

// { dg-output-file "comptime-type-expr-1.out" }
