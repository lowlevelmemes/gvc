// As with the official compiler, a mutable field of a struct literal that
// a mutable variable is given refers to no immutable variable.
struct S {
	p &u32
}

struct T {
mut:
	p &u32
}

// Nor in generic functions, as with the official compiler.
fn generic[T](v T) T {
	bar := u32(5)
	mut t := T2{
		p: &bar
	}
	println(*t.p)
	return v
}

struct T2 {
mut:
	p &u32
}

fn main() {
	println(generic(1))
	bar := u32(2)
	mut x := u32(3)
	mut d := T{
		p: &bar // { dg-error "'bar' is immutable, cannot have a mutable reference to an immutable object" }
	}
	d = T{&bar} // { dg-error "'bar' is immutable, cannot have a mutable reference to an immutable object" }
	d = T{
		p: &x
	}
	// An immutable field, or an immutable variable, may.
	mut e := S{
		p: &bar
	}
	f := T{
		p: &bar
	}
	unsafe {
		mut g := T{
			p: &bar
		}
		println(*g.p)
	}
	println(*d.p + *e.p + *f.p)
}
