// grow_len(n) appends n zeroed elements, as the builtin array.grow_len.
fn main() {
	mut w := [1, 2]
	unsafe { w.grow_len(3) }
	println(w)
}

// { dg-do run }
// { dg-output-file "grow-len.out" }
