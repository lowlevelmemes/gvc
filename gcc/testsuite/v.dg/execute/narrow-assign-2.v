// As with the official compiler, a narrowed value given the value of a
// call that is passed it as a `mut` argument and gives its declared sum
// type stays narrowed; one given another call's value does not.
type Sum = Struct | int

struct Struct {
mut:
	value int
}

fn update(mut s Struct) Sum {
	s.value += 1
	return s
}

fn plain(s Struct) Sum {
	return s
}

fn main() {
	mut s := Sum(Struct{
		value: 1
	})
	if mut s is Struct {
		s = update(mut s)
		println(s.value)
	}
	mut t := Sum(Struct{
		value: 4
	})
	if mut t is Struct {
		t = plain(t)
		println(t)
	}
	println(s)
}

// { dg-do run }
// { dg-output "2(\r\n|\n|\r)Sum\\(Struct\\{(\r\n|\n|\r)    value: 4(\r\n|\n|\r)\\}\\)(\r\n|\n|\r)Sum\\(Struct\\{(\r\n|\n|\r)    value: 2(\r\n|\n|\r)\\}\\)" }
