// A shared field that a reflection loop gives needs a lock to be read.
struct MyS {
	a     int
	cache shared []int
}

fn show[T](val T) {
	$for field in T.fields {
		x := val.$(field.name) // { dg-error "needs an explicit 'lock' or 'rlock' block" }
		println(x)
	}
}

fn main() {
	show(MyS{})
}
