// As with the official V compiler, attributes that neither the compiler
// nor a schema of @[attribute] validates are deprecated: those of
// functions, structs, interfaces, enums, struct fields and enum values.
module main

@[unknown_fn_attr] // { dg-warning "unknown attribute 'unknown_fn_attr'; unvalidated attributes are deprecated" }
fn f() {}

@[inline; unknown_second] // { dg-warning "unknown attribute 'unknown_second'" }
fn g() {}

@[unknown_struct_attr] // { dg-warning "unknown attribute 'unknown_struct_attr'" }
struct St {
	a int @[unknown_field_attr] // { dg-warning "unknown attribute 'unknown_field_attr'" }
	b int @[json: 'b2']
}

@[unknown_enum_attr] // { dg-warning "unknown attribute 'unknown_enum_attr'" }
enum En {
	x @[unknown_value_attr] // { dg-warning "unknown attribute 'unknown_value_attr'" }
}

@[unknown_iface_attr] // { dg-warning "unknown attribute 'unknown_iface_attr'" }
interface If {
	m() int
}

@[attribute]
struct MyAttr {
	level int
}

@[MyAttr(level: 1)]
fn uses_schema() {}

@['string attribute']
fn uses_string() {}

@[if no_such_flag ?]
fn conditional() {}

@[cold]
fn cold_fn() {}

fn main() {
	f()
	g()
	_ = St{}
	_ = En.x
	uses_schema()
	uses_string()
	conditional()
	cold_fn()
}
