// gvc reads no C headers, so a C struct that the program does not declare,
// or declares without its fields, is good for references to it only.
struct C.opaque {}

struct C.known {
	a i32
	b i32
}

struct Holder {
	a int
	u C.undeclared // { dg-error "unknown type .C.undeclared." }
	o C.opaque // { dg-error "declared without fields" }
	k C.known
	p &C.undeclared = unsafe { nil }
	q &C.opaque     = unsafe { nil }
}

struct Array {
	many [4]C.opaque // { dg-error "declared without fields" }
	some []C.undeclared // { dg-error "unknown type .C.undeclared." }
}

fn C.give_opaque() C.opaque
fn C.give_pointer() &C.opaque
fn C.give_known() C.known

fn literals() {
	a := C.another{} // { dg-error "unknown type .C.another." }
	b := C.opaque{} // { dg-error "declared without fields" }
	c := C.known{}
	d := &C.opaque{} // { dg-error "declared without fields" }
	_ = a
	_ = b
	_ = c
	_ = d
}

fn others(p &C.opaque, k &C.known) {
	a := *p // { dg-error "declared without fields" }
	b := *k
	c := C.give_opaque() // { dg-error "declared without fields" }
	d := C.give_pointer()
	e := C.give_known()
	f := [2]C.opaque{} // { dg-error "declared without fields" }
	g := sizeof(C.opaque) // { dg-error "declared without fields" }
	h := sizeof(C.known)
	_ = a
	_ = b
	_ = c
	_ = d
	_ = e
	_ = f
	_ = g
	_ = h
}

fn main() {
	literals()
}
