// { dg-do run }
// Function types with modifiers as type arguments, which are other types.

fn is_mapper[T]() bool {
	$if T is fn (int) int {
		return true
	} $else {
		return false
	}
}

fn forward[T]() bool {
	return is_mapper[T]()
}

fn main() {
	println(is_mapper[fn (int) int]())
	println(is_mapper[shared fn (int) int]())
	println(is_mapper[atomic fn (int) int]())
	println(forward[fn (int) int]())
	println(forward[atomic fn (int) int]())
}

// { dg-output-file "atomic-targ-1.out" }
