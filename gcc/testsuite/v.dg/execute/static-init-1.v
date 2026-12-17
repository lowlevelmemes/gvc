// A local static that is initialized at run time compiles.
@[unsafe]
fn next() int {
	mut static fibs := []int{}
	fibs << fibs.len
	return fibs.len
}

fn main() {
	unsafe {
		next()
		next()
		println(next())
	}
}

// { dg-do run }
// { dg-output-file "static-init-1.out" }
