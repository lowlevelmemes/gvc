// A bool is an integer to C.
fn C.abs(number i32) i32

fn main() {
	println(C.abs(true))
	v := false
	println(C.abs(v))
}

// { dg-output-file "c-bool-arg-1.out" }
