// The constants that a function called by an initializer reads are
// initialized first, wherever they are declared.
// { dg-do run }
// { dg-output-file "const-order-1.out" }

struct Cfg {
	name  string = default_name
	inner Inner
}

struct Inner {
	level int = levels[1]
}

struct Vec {
	x int
}

enum Kind {
	low
	high
}

const direct = through()
const in_method = Vec{1}.scaled()
const in_operator = (Vec{1} + Vec{2}).x
const in_default = Cfg{}
const in_match = pick(.high)
const in_or = find('b') or { -1 }
const in_callback = [1, 2].map(scale(it))
const in_interp = 'v${show()}'
const chained = direct.len + in_method

const text = ['a', 'b'].join('-')
const factor = [2, 3].len * 5
const default_name = text.to_upper()
const levels = [3, 4, 5]
const names = {
	Kind.low: 'low'
	.high:    'high'
}
const table = {
	'a': 1
	'b': 2
}

fn through() string {
	return second_step()
}

fn second_step() string {
	if text.len > 100 {
		return 'never'
	}
	return text.replace('-', '+')
}

fn (v Vec) scaled() int {
	return v.x * factor
}

fn (a Vec) + (b Vec) Vec {
	return Vec{(a.x + b.x) * factor}
}

fn pick(k Kind) string {
	return match k {
		.low { 'other' }
		.high { names[k] }
	}
}

fn find(s string) ?int {
	return table[s] or { return none }
}

fn scale(n int) int {
	return n * factor
}

fn show() string {
	return text
}

// A function that only names a constant that needs the one it initializes.
const base = start(false)
const derived = base + 1

fn start(again bool) int {
	if again {
		return derived
	}
	return 40
}

fn main() {
	println(direct)
	println(in_method)
	println(in_operator)
	println(in_default)
	println(in_match)
	println(in_or)
	println(in_callback)
	println(in_interp)
	println(chained)
	println('${base} ${derived}')
}
