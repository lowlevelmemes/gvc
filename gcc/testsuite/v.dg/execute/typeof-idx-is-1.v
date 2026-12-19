// { dg-do run }
// Conditions on typeof[T]().idx are ones on T, and a voidptr is a $pointer, as
// with the official compiler.

fn idx[T](a T) int {
	$if typeof[T]().idx is $int {
		return 1
	} $else $if typeof[T]().idx is $string {
		return 2
	}
	return 0
}

fn pointer[T](x T) bool {
	$if T is $pointer {
		return true
	} $else {
		return false
	}
}

fn main() {
	println(idx(1))
	println(idx('a'))
	println(idx([1]))
	unsafe {
		println(pointer(voidptr(1)))
		println(pointer(&int(1)))
		println(pointer(1))
	}
}

// { dg-output-file "typeof-idx-is-1.out" }
