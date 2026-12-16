const pi = 3.14
const world = '世界'
const numbers = [1, 2, 3]

struct Color {
	r int
	g int
	b int
}

fn rgb(r int, g int, b int) Color {
	return Color{
		r: r
		g: g
		b: b
	}
}

const red = Color{
	r: 255
	g: 0
	b: 0
}
const blue = rgb(0, 0, 255)
const size = 4
const twice = size * 2

__global (
	counter int
	name    = 'global'
)

fn bump() {
	counter++
}

fn init() {
	counter = 10
}

@[unsafe]
fn static_counter() int {
	mut static x := 42
	x++
	return x
}

fn main() {
	println(pi)
	println(world)
	println(numbers)
	println(red)
	println(blue.b)
	println(twice)
	arr := [size]int{}
	println(arr.len)
	bump()
	bump()
	println(counter)
	println(name)
	println(unsafe { static_counter() })
	println(unsafe { static_counter() })
	mut a := f32(0)
	a = 1
	a = 6 * size
	println(a)
	println(sizeof(Color))
	println(__offsetof(Color, g))
}

// { dg-do run }
// { dg-output-file "consts.out" }
