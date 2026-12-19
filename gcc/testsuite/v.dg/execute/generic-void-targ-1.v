// As with the official compiler, `void` may be the type argument of a
// generic function, also of one used as a value.
fn call_cb[T](callback fn () T) int {
	$if T is void {
		callback()
		return 0
	} $else {
		return int(callback())
	}
}

fn forward[T](callback fn () T) int {
	return call_cb[T](callback)
}

fn nothing() {
	println('nothing')
}

fn main() {
	println(call_cb[void](nothing))
	println(call_cb(nothing))
	println(call_cb[int](fn () int {
		return 5
	}))
	println(forward[void](nothing))
	cb := call_cb[void]
	println(cb(nothing))
}

// { dg-output-file "generic-void-targ-1.out" }
