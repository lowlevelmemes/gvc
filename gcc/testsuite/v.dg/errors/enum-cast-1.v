// Numbers become enums only in unsafe code.
enum Color {
	red
	green
}

@[flag]
enum Perm {
	read
	write
}

type Hue = Color

fn main() {
	n := 1
	_ = Color(n) // { dg-error "casting numbers to enums, should be done inside" }
	_ = Hue(1) // { dg-error "casting numbers to enums, should be done inside" }
	_ = unsafe { Color(n) }
	_ = unsafe { Color(1) }
	_ = unsafe { Color(7) } // { dg-warning "7 does not represent a value of enum Color" }
	_ = unsafe { Perm(3) }
	_ = unsafe { Perm(4) } // { dg-warning "4 does not represent a value of enum Perm" }
	_ = Color(Color.green)
}
