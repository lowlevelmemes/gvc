// { dg-options "-fv-strictly-conforming" }
// The official compiler reads the shared fields that reflection loops
// give without a lock.
struct MyS {
	a     int
	cache shared []int
}

fn show[T](val T) {
	$for field in T.fields {
		x := val.$(field.name)
		println(x)
	}
}

fn main() {
	show(MyS{})
}

// { dg-output-file "reflect-shared-lock-3.out" }
