// { dg-output-file "array-lit-enum-spaced-1.out" }
// In array literals, ` .name` apart from what precedes it is the next
// element; fixed arrays of maps.
enum Animal {
	cat
	dog
	rabbit
}

fn main() {
	a := [Animal.cat .dog .rabbit]
	println(a)
	b := [1 2 3]
	println(b)
	mut arr := [2][3]map[string]string{}
	arr[0][1]['a'] = 'b'
	println(arr)
	names := ['x'.to_upper(), 'y'.repeat(2)]
	println(names)
}
