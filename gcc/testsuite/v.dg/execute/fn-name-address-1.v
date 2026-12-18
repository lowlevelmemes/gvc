// As with the official compiler, & of the name of a function taken as a
// voidptr, or called, is the function, while & of a variable holding one
// is the variable's address.
type Callback = fn () int

fn five() int {
	return 5
}

fn main() {
	println(voidptr(&five) == voidptr(five))
	value := Callback(five)
	println(voidptr(&value) != voidptr(five))
	println(value())
	println((&five)())
	p := voidptr(five)
	println(&five == p)
}

// { dg-do run }
// { dg-output "true(\r\n|\n|\r)true(\r\n|\n|\r)5(\r\n|\n|\r)5(\r\n|\n|\r)true" }
