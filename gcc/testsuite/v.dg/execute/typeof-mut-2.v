// { dg-do run }
// { dg-output-file "typeof-mut-2.out" }

struct Point {
mut:
	x int
}

interface Named {}

struct Dog {
	name string
}

fn struct_name(mut a ?Point) string {
	return typeof(a).name
}

fn smart(mut a ?Point) string {
	if a != none {
		return typeof(a).name
	}
	return 'none'
}

fn generic_option_name[T](mut a ?T) string {
	return typeof(a).name
}

fn generic_name[T](mut a T) string {
	return '${T.name} ${typeof(a).name}'
}

fn iface_names(a Named) []string {
	mut names := []string{}
	if a is Dog {
		names << typeof(a).name
	}
	names << typeof(a).name
	return names
}

fn main() {
	// A `mut a ?T` parameter holds a reference to the caller's value.
	mut p := ?Point(Point{1})
	println(struct_name(mut p))
	println(smart(mut p))
	println(generic_option_name(mut p))
	mut i := ?int(3)
	println(generic_option_name(mut i))
	// A generic `mut a T` one is a reference too.
	println(generic_name(mut p))
	mut plain := Point{}
	println(generic_name(mut plain))
	mut r := &Point{1}
	println(generic_name(mut r))
	mut arr := [1]
	println(generic_name(mut arr))
	// As are those of function literals.
	name := fn (mut a ?Point) string {
		return typeof(a).name
	}
	println(name(mut p))
	pname := fn (mut a Point) string {
		return typeof(a).name
	}
	println(pname(mut plain))
	// A value narrowed from an interface is a reference to what it
	// holds.
	println(iface_names(Named(Dog{'x'})))
}
