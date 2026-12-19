// As with the official compiler, `unsafe { nil }` of a sum type with one
// variant that is a pointer is that variant, null.
type Namable = string | charptr

fn takes_name(name Namable) bool {
	if name is charptr {
		return name == unsafe { nil }
	}
	return false
}

fn main() {
	println(takes_name(unsafe { nil }))
	println(takes_name('x'))
	n := Namable(unsafe { nil })
	println(n is charptr)
}

// { dg-output-file "sum-nil-pointer-1.out" }
