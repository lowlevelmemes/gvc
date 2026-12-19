// A reflected field given to a voidptr parameter of a V function is
// given by its address, as a field is, as with the official compiler.
struct Rec {
	name  string
	count int
	other &int = unsafe { nil }
}

fn is_null(p voidptr) bool {
	return p == unsafe { nil }
}

fn main() {
	r := Rec{
		name: 'x'
		count: 3
	}
	$for field in Rec.fields {
		null := is_null(r.$(field.name))
		println('${field.name} ${null}')
	}
}

// { dg-output-file "reflect-voidptr-1.out" }
