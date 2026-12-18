// As with the official compiler, a variable is not given a reference to a
// constant.
const foo = u32(1)

fn main() {
	p := &foo // { dg-error "cannot have mutable reference to constant 'foo'" }
	println(*p)
	mut x := u32(2)
	mut q := &x
	q = &foo // { dg-error "cannot have mutable reference to constant 'foo'" }
	println(*q)
	unsafe {
		r := &foo // { dg-error "cannot have mutable reference to constant 'foo'" }
		println(*r)
	}
}
