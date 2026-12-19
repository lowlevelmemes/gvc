// A closure's capture of a mut parameter or receiver refers to the
// caller's value as the parameter does: `&T(v)` is a reference to it,
// typeof names a reference, and dump shows one, as with the official
// compiler.
struct V {
mut:
	n int
}

fn (mut v V) bump(a int) {
	v.n += a
}

fn (mut v V) explicit_ref() {
	fn [mut v] () {
		mut e := &V(v)
		e.bump(10)
	}()
}

fn (mut v V) alias_copy() {
	fn [mut v] () {
		mut a := v
		a.bump(100)
		println(typeof(a).name)
	}()
}

fn (mut v V) direct_alias() {
	mut a := v
	a.bump(1000)
	println(typeof(a).name)
}

fn (mut v V) show() {
	fn [mut v] () {
		dump(v)
		println(typeof(v).name)
	}()
}

fn shows(mut v V) {
	fn [mut v] () {
		dump(v)
		println(typeof(v).name)
	}()
}

fn main() {
	mut v := V{}
	v.explicit_ref()
	println(v.n)
	v.alias_copy()
	println(v.n)
	v.direct_alias()
	println(v.n)
	v.show()
	shows(mut v)
}

// { dg-output-file "closure-mut-capture-ref-1.out" }
