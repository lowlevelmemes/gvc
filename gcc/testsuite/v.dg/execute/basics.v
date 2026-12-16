fn add(x int, y int) int {
	return x + y
}

fn sub(x int, y int) int {
	return x - y
}

fn foo() (int, int) {
	return 2, 3
}

fn fact(n int) int {
	if n <= 1 {
		return 1
	}
	return n * fact(n - 1)
}

fn main() {
	println(add(77, 33))
	println(sub(100, 50))
	a, b := foo()
	println(a)
	println(b)
	c, _ := foo()
	println(c)
	name := 'Bob'
	age := 20
	large_number := i64(9999999999)
	println(name)
	println(age)
	println(large_number)
	mut x := 0
	mut y := 1
	println('${x}, ${y}')
	x, y = y, x
	println('${x}, ${y}')
	println(fact(10))
	f := 3.14
	println(f)
	println(1.0)
	println(0.1 + 0.2)
	println(100.0)
	println(1e20)
	println(true)
	println(!true)
	println(10 / 3)
	println(10 % 3)
	println(-10 % 7)
	println(7.0 / 2)
	u := u16(12)
	v := 13 + u
	println(v)
	println(typeof(v).name)
	println(1 << 10)
	println(0x7B)
	println(0b01111011)
	println(0o173)
	println(1_000_000)
	println(`A`)
	println(u8(65))
	println(int(`a`))
	s := 'hello 🌎'
	println(s.len)
	println(name[0])
	println(name[1..3])
	println('age = ${age}')
	println('${x:5}|${y:-5}|')
	println('[${3.14159:.2f}]')
	println('[${255:x}] [${255:X}] [${8:b}] [${8:o}]')
	println('[${10.0000:.2}] [${10.0000:.2f}]')
	println('[${int(123):010}] [${int(123):+05}]')
}

// { dg-do run }
// { dg-output-file "basics.out" }
