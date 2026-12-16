struct Point {
	x int
	y int
}

struct Foo {
	n   int
	s   string
	a   []int
	pos int = -1
}

struct User {
	name          string
	age           int
	is_registered bool
}

fn register(u User) User {
	return User{
		...u
		is_registered: true
	}
}

struct Size {
mut:
	width  int
	height int
}

fn (s &Size) area() int {
	return s.width * s.height
}

struct Button {
	Size
	title string
}

@[params]
struct ButtonConfig {
	text        string
	is_disabled bool
	width       int = 70
	height      int = 20
}

fn new_button(c ButtonConfig) &ButtonConfig {
	return &ButtonConfig{
		...c
	}
}

struct Counter {
mut:
	value int
}

fn (mut c Counter) inc() {
	c.value++
}

fn (c Counter) get() int {
	return c.value
}

fn User.new(name string) User {
	return User{
		name: name
	}
}

struct Color {
	r int
	g int
	b int
}

pub fn (c Color) str() string {
	return '{${c.r}, ${c.g}, ${c.b}}'
}

fn main() {
	mut p := Point{
		x: 10
		y: 20
	}
	println(p.x)
	p = Point{10, 30}
	println(p.y)
	println(p)
	ptr := &Point{10, 10}
	println(ptr.x)
	println(ptr)
	f := Foo{}
	println(f.pos)
	println(f.a.len)
	println(f)
	mut user := User{
		name: 'abc'
		age:  23
	}
	user = register(user)
	println(user)
	mut button := Button{
		title:  'Click me'
		height: 2
	}
	button.width = 3
	println(button.area())
	println(button.Size.area())
	println(button)
	b := new_button(text: 'Click me', width: 100)
	println(b.height)
	println(b.width)
	b2 := new_button()
	println(b2.width)
	mut c := Counter{}
	c.inc()
	c.inc()
	println(c.get())
	u := User.new('Zed')
	println(u.name)
	red := Color{255, 0, 0}
	println(red)
	println('${red}')
	println(p == Point{10, 30})
	anon := struct {
		name: 'x'
		age:  3
	}
	_ = anon
}

// { dg-do run }
// { dg-output-file "structs.out" }
