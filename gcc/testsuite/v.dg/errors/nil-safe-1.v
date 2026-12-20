// Outside unsafe code a nil is no reference, function or interface, also in an
// option or a sum, or from an `if`.
// { dg-do compile }

struct View {
	x int
}

interface Shape {
	x int
}

type Callback = fn () string
type Maybe = &View | int

struct Window {
	a ?&View = nil // { dg-error "cannot assign 'nil' to option value" }
	b fn () = nil // { dg-error "'nil' is only allowed in 'unsafe' code" }
}

fn show(a ?&View) {
	println(a == none)
}

fn call(a Callback) {
	println(a())
}

fn get() ?&View {
	return nil // { dg-error "'nil' is only allowed in 'unsafe' code" }
}

fn main() {
	show(nil) // { dg-error "'nil' is only allowed in 'unsafe' code" }
	call(nil) // { dg-error "'nil' is only allowed in 'unsafe' code" }
	mut a := ?&View(none)
	a = nil // { dg-error "cannot assign 'nil' to option value" }
	b := [?&View(none), nil] // { dg-error "'nil' is only allowed in 'unsafe' code" }
	c := Shape(nil) // { dg-error "'nil' is only allowed in 'unsafe' code" }
	d := Maybe(nil) // { dg-error "'nil' is only allowed in 'unsafe' code" }
	mut m := map[string]?&View{}
	m['a'] = nil // { dg-error "cannot assign 'nil' to option value" }
	e := Callback{} // { dg-error "functions must be defined, not instantiated like structs" }
	g := Callback(nil) // { dg-error "'nil' is only allowed in 'unsafe' code" }
	show(unsafe { nil })
	f := ?&View(unsafe { nil })
	println(b.len + m.len)
	_, _, _, _, _ := c, d, e, f, g
	_ := get()
	_ := Window{}
}
