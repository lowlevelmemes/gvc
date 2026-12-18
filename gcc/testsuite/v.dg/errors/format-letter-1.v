// As with the official compiler, the letter of a format has to suit the
// type of what it formats, and only floats take a precision with one.
enum Colour {
	red
}

struct Point {
	x int
}

fn main() {
	r := `a`
	b := true
	e := Colour.red
	n := 5
	s := Point{}
	println('${r:u}') // { dg-error "illegal format specifier 'u' for type 'rune'" }
	println('${b:d}') // { dg-error "illegal format specifier 'd' for type 'bool'" }
	println('${e:d}') // { dg-error "illegal format specifier 'd' for type 'Colour'" }
	println('${42:.2f}') // { dg-error "precision specification only valid" }
	println('${3.5:d}') // { dg-error "illegal format specifier 'd' for type 'f64'" }
	println('${n:r}') // { dg-error "illegal format specifier 'r' for type 'int'" }
	println('${[1]:d}') // { dg-error "illegal format specifier 'd' for type '.\]int'" }
	println('${n:p}') // { dg-error "illegal format specifier 'p' for type 'int'" }
	println('${'s':x}') // { dg-error "illegal format specifier 'x' for type 'string'" }
	println('${n:u}') // { dg-error "illegal format specifier 'u' for type 'int'" }
	println('${u128(5):d}') // { dg-error "illegal format specifier 'd' for type 'u128'" }
	println('${s:d}') // { dg-error "illegal format specifier 'd' for type 'Point'" }
	println('${uint(4):d}') // { dg-error "illegal format specifier 'd' for type 'uint'" }
	println('${f32(1):d}') // { dg-error "illegal format specifier 'd' for type 'f32'" }
	println('${n:q}') // { dg-error "unknown format specifier 'q'" }
}
