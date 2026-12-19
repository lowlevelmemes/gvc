// `obj.$m()` calls the method of the variable of a loop over methods of
// any name, and `obj.$name()` the method that an immutable local of a
// string known at compile time names.
struct Test {}

fn (t Test) a() int {
	return 1
}

fn (t Test) b() int {
	return 2
}

fn (t Test) s() string {
	return 'test'
}

fn main() {
	t := Test{}
	$for m in Test.methods {
		$if m.return_type is int {
			println(t.$m())
		}
	}
	name := 'b'
	println(t.$name())
	other := 's'
	r := t.$other()
	println(r)
}

// { dg-output-file "reflect-call-name-1.out" }
