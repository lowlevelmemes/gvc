// As with the official compiler, void, literals, threads and nil have
// fixed type indexes too.
struct Thing {}

fn (t Thing) nothing() {}

fn (t Thing) number() int {
	return 1
}

fn main() {
	$for m in Thing.methods {
		println('${m.name} ${m.return_type}')
	}
	println(typeof[void]().idx)
	println(typeof(1).idx)
	println(typeof(1.5).idx)
}

// { dg-do run }
// { dg-output "nothing 1(\r\n|\n|\r)number 8(\r\n|\n|\r)1(\r\n|\n|\r)8(\r\n|\n|\r)17" }
