// { dg-do compile }
// A C symbol without a type, and a macro, need a declaration.

fn main() {
	a := C.some_symbol // { dg-error "unknown C symbol" }
	b := int(C.SOME_MACRO) // { dg-error "unknown C symbol" }
	println(a)
	println(b)
}
