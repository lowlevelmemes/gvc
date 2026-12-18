// $for over the fields of a value that is a reference reflects on what it
// refers to, and $zero takes typeof expressions and gives the elements of a
// fixed array of structs their defaults, as with the official compiler.
struct Doc {
	title string = 'untitled'
	n     int
}

struct Colors {
	normal []int = [1, 2]
	other  string
}

fn (c &Colors) show() {
	$for f in c.fields {
		println(f.name)
	}
}

fn zero_of[T]() T {
	return $zero(typeof[T]())
}

fn main() {
	c := &Colors{}
	c.show()
	d := zero_of[Doc]()
	println(d.title)
	a := $zero([2]Doc)
	println(a[1].title)
	println(zero_of[int]())
}

// { dg-do run }
// { dg-output-file "comptime-ref-fields-1.out" }
