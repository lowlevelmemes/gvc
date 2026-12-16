// Values of many types computed by compile-time evaluation.
struct Point {
	x int
	y f32
}

struct Shape {
	name   string
	points []Point
	tags   map[string]int
	fixed  [3]u8
	maybe  ?int
}

type Num = int | string | Point

enum Color as u8 {
	red
	green = 5
	blue
}

fn text() string {
	return 'tab\there "quoted" \'single\' \\ nul:\x00 end ✓\n'
}

fn floats() []f64 {
	return [0.1, -0.0, 1e300, 3.141592653589793, 1.0 / 3.0]
}

fn shape() Shape {
	mut m := map[string]int{}
	m['a'] = 1
	m['b'] = -2
	return Shape{
		name: 'tri'
		points: [Point{1, 1.5}, Point{-2, 2.25}]
		tags: m
		fixed: [u8(1), 2, 255]!
		maybe: 7
	}
}

fn none_opt() ?string {
	return none
}

fn nums() []Num {
	return [Num(1), Num('two'), Num(Point{3, 0.5})]
}

fn big() u128 {
	return (u128(1) << 100) + u128(255)
}

fn neg_big() i128 {
	return -(i128(1) << 90)
}

fn color() Color {
	return .blue
}

fn nested() [][]string {
	return [['a', 'b'], [], ['c']]
}

fn table() [4]u32 {
	mut t := [4]u32{}
	for i in 0 .. 4 {
		t[i] = u32(0xffffffff) - u32(i)
	}
	return t
}

const t_text = $comptime(text())
const t_floats = $comptime(floats())
const t_shape = $comptime(shape())
const t_none = $comptime(none_opt())
const t_nums = $comptime(nums())
const t_big = $comptime(big())
const t_neg = $comptime(neg_big())
const t_color = $comptime(color())
const t_nested = $comptime(nested())
const t_table = $comptime(table())
const t_f32 = $comptime(f32(16777216.0) + f32(1.0))
const t_u64 = $comptime(u64(0xffffffffffffffff))
const t_rune = $comptime(`界`)
const t_bool = $comptime(1 < 2)

fn main() {
	assert t_text == text()
	println(t_text.len)
	println(t_floats)
	assert t_floats == floats()
	println(t_shape)
	assert t_shape.points == shape().points
	println(t_none)
	println(t_nums)
	println(t_big)
	println(t_neg)
	println(t_color)
	println(t_nested)
	println(t_table)
	println(t_f32)
	println(t_u64)
	println(t_rune)
	println(t_bool)
}

// { dg-do run }
// { dg-output-file "ctfe-1.out" }
