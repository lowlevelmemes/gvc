// As with the official compiler, the fields of an interface value that
// holds a null reference read as zero.
interface Position {
	id string
	x  int
}

struct Point {
	id string
	x  int
}

fn main() {
	nil_point := unsafe { &Point(nil) }
	p := Position(nil_point)
	println(p.x)
	println(p.id.len)
	println(p is Point)
	mut q := p
	println(q.x)
}

// { dg-do run }
// { dg-output "0(\r\n|\n|\r)0(\r\n|\n|\r)true(\r\n|\n|\r)0" }
