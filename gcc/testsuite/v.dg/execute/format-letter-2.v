// As with the official compiler, a format letter that suits the type of
// what it formats formats it.
enum Colour {
	red
}

type MyInt = int

struct Point {
	x int
}

fn main() {
	r := `a`
	b := true
	e := Colour.red
	mi := MyInt(3)
	mut ml := 5
	ip := &ml
	s := Point{}
	println('${r:d}|${u8(65):c}|${i128(-5):d}|${mi:d}|${mi:s}|${ip:d}|${ip:x}')
	println('${s:s}|${b:s}|${e:s}|${42:.2}|${3.5:.2}|${66:c}|${uint(4):u}')
	println('${r:c}|${r:x}|${mi:x}|${u16(9):05u}|${-3:d}|${7:o}|${5:b}')
}

// { dg-do run }
// { dg-output "a\\|A\\|-5\\|3\\|3\\|5\\|5(\r\n|\n|\r)Point\\{(\r\n|\n|\r)    x: 0(\r\n|\n|\r)\\}\\|true\\|red\\|42\\|3\\.5\\|B\\|4(\r\n|\n|\r)a\\|61\\|3\\|00009\\|-3\\|7\\|101" }
