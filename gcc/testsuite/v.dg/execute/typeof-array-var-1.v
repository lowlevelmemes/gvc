// typeof of a variable named `array` is the type of the variable.
fn main() {
	array := [1, 2, 3]
	println(typeof(array).name)
	println(array[1])
	for array2 in [array] {
		println(typeof(array2).name)
	}
}

// { dg-output-file "typeof-array-var-1.out" }
