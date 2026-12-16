// V functions take integer arguments of other types only where those
// promote to the parameter's type, and char converts only explicitly.
fn take_i32(x i32) i32 {
	return x
}

fn take_u8(x u8) u8 {
	return x
}

fn main() {
	a := i64(1)
	println(take_i32(a)) // { dg-error "cannot use 'i64' as 'i32' in argument" }
	b := u32(2)
	println(take_u8(b)) // { dg-error "cannot use 'u32' as 'u8' in argument" }
	c := char(65)
	d := int(0)
	e := d + 1
	mut f := i32(0)
	f = c // { dg-error "cannot use 'char' as 'i32' in assignment" }
	println(e + f)
}
