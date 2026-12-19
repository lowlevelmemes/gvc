// As V's documentation has it, $zero(T) applies the defaults of a struct's
// fields without checking whether required ones are supplied.
struct Rec {
	n int @[required]
	m int = 4
}

struct Outer {
	r Rec
	s string @[required]
}

fn zero[T]() T {
	return $zero(T)
}

fn main() {
	println(zero[Rec]())
	println($zero(Rec))
	println($zero(Outer))
	p := $new(Rec)
	println(p.m)
}

// { dg-output-file "zero-required-1.out" }
