// &C.name(p).field is the field of what the cast &C.name(p) refers to, as
// with the names of V types.
struct C.overlay {
mut:
	first  voidptr
	second voidptr
}

fn main() {
	x := 5
	mut pair := [voidptr(&x), unsafe { nil }]!
	unsafe {
		p := &C.overlay(&pair[0]).first
		println(p == voidptr(&x))
		println(typeof(p).name)
	}
}

// { dg-output-file "c-cast-field-1.out" }
