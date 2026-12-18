// As with the official compiler, a cast of a scalar to an option of
// another scalar casts it to that scalar: ?int(false) is Option(0).
module main

fn main() {
	println(?int(false))
	mut v1 := ?bool(1)
	println(v1)
	v1 = ?bool(0)
	println(v1)
	println(?f32(3))
	println(?int(2.7))
}

// { dg-do run }
// { dg-output "Option\\(0\\)(\r\n|\n|\r)Option\\(true\\)(\r\n|\n|\r)Option\\(false\\)(\r\n|\n|\r)Option\\(3.0\\)(\r\n|\n|\r)Option\\(2\\)" }
