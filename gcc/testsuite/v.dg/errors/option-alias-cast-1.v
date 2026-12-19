// A conversion to an alias of an option is written `?M(x)`, as with the
// official compiler.

type Str = ?string

fn main() {
	a := ?Str('x')
	b := Str('y') // { dg-error "alias to Option type requires to be used as Option type" }
	println(a)
	println(b)
}
