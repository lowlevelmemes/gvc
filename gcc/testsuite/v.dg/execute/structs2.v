struct Record {
	a         int
	mut     b int
	pub     c int
	pub mut d int
}

struct User {
	name string
mut:
	is_registered bool
}

fn User.new(name string) User {
	return User{
		name: name
	}
}

fn (mut u User) register() {
	u.is_registered = true
}

fn (u User) greet(greeting string) string {
	return '${greeting}, ${u.name}'
}

struct Position {
	x int
	y int
}

struct ButtonConfig {
	width int
}

struct Button {
	Position
	width int
}

@[params]
struct Opts {
	text   string
	width  int = 70
	height int = 20
}

fn new_box(c Opts) string {
	return '${c.text} ${c.width}x${c.height}'
}

struct Vec {
	x int
	y int
}

fn (a Vec) + (b Vec) Vec {
	return Vec{a.x + b.x, a.y + b.y}
}

fn (a Vec) - (b Vec) Vec {
	return Vec{a.x - b.x, a.y - b.y}
}

fn (a Vec) == (b Vec) bool {
	return a.x == b.x && a.y == b.y
}

fn (a Vec) < (b Vec) bool {
	return a.x < b.x
}

fn (a Vec) str() string {
	return '{${a.x}, ${a.y}}'
}

struct Buffer {
mut:
	data []int
}

fn (b Buffer) [] (index int) int {
	return b.data[index]
}

fn (mut b Buffer) []= (index int, value int) {
	b.data[index] = value
}

struct Foo {
	a i32
	b i32
}

union ThirtyTwo {
	a u32
	b [4]u8
}

struct Book {
	author struct {
		name string
		age  int
	}
	title string
}

fn main() {
	mut r := Record{
		a: 1
		b: 2
		c: 3
		d: 4
	}
	r.b = 5
	r.d = 6
	println(r)
	mut u := User.new('Ann')
	make_user := User.new
	u2 := make_user('Bob')
	reg := User.register
	reg(mut u)
	println(u.is_registered)
	println(u2.name)
	g := User.greet
	println(g(u2, 'Hi'))
	config := ButtonConfig{
		width: 80
	}
	button := Button{
		...config
		x: 10
		y: 20
	}
	println('${button.width} ${button.Position.x} ${button.y}')
	println(new_box(text: 'box'))
	println(new_box(text: 'b2', width: 5))
	println(new_box())
	a := Vec{2, 3}
	b := Vec{4, 5}
	mut c := Vec{1, 2}
	println(a + b)
	println(a - b)
	c += a
	println(c)
	println(a == Vec{2, 3})
	println(a != b)
	println(a < b)
	println(a > b)
	println(a <= b)
	mut buf := Buffer{
		data: [1, 2, 3]
	}
	buf[1] = 20
	println(buf[1])
	println(sizeof(Foo))
	println(__offsetof(Foo, b))
	t := ThirtyTwo{
		a: 0x04030201
	}
	unsafe {
		println(t.b[0])
		println(t.b[3])
	}
	book := Book{
		author: struct {
			name: 'Samantha Black'
			age:  24
		}
	}
	println(book.author.name)
	mut flag := true
	flag &&= false
	println(flag)
	flag ||= true
	println(flag)
	println(true != false)
	println(isreftype(string))
	println(isreftype(int))
	println(typeof(a).name)
	println(typeof(42).name)
	x := 5
	if _likely_(x > 0) {
		println('likely')
	}
}

// { dg-do run }
// { dg-output-file "structs2.out" }
