// As with the official compiler, a union literal that gives no member a
// value gives its member with a default value that value.
union Num {
	a u8
	x int = 2
	y i64
}

fn main() {
	n := Num{}
	println(unsafe { n.x })
}

// { dg-do run }
// { dg-output "2" }
