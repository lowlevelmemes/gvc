// { dg-output-file "sizeof-typeof-1.out" }
// sizeof(typeof(x)) is the size of the type of x.
type Handler = fn () int

fn one() int {
	return 1
}

fn main() {
	a := [one, one]!
	println(sizeof(a) == sizeof(typeof(a)))
	println(sizeof(typeof(a)) == 2 * sizeof(Handler))
	x := u16(5)
	println(sizeof(typeof(x)))
	s := 'abc'
	println(sizeof(typeof(s)) == sizeof(string))
}
