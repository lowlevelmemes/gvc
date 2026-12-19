// `as` of a sum narrowed to a variant that is a reference to the sum
// takes the sum, as with the official compiler, while `as` of a plain
// reference to the sum takes what it refers to.
type SelfRef = int | &SelfRef

fn main() {
	inner := SelfRef(71)
	wrapped := SelfRef(&inner)
	assert wrapped is &SelfRef
	stored := wrapped as &SelfRef
	println(*stored == inner)
	println(voidptr(stored) == voidptr(&inner))
	if wrapped is &SelfRef {
		again := wrapped as &SelfRef
		println(voidptr(again) == voidptr(&inner))
	}
	other := SelfRef(&inner)
	p := &other
	q := p as &SelfRef
	println(voidptr(q) == voidptr(&inner))
}

// { dg-output-file "sum-self-ref-as-1.out" }
