// { dg-do run }
// As with the official compiler, a str[T]() of an alias prints its values, and
// the str() of the type that it names is not compiled for them.

struct Box[T] {
	val T
}

struct Over[T] {
	val T
}

type IntBox = Box[int]

type OverInts = Over[[]int]

type Ints = []int

type Parser[T] = fn (string) T

fn (box IntBox) str[T]() string {
	return 'IntBox ${box.val} ${typeof[T]().name}'
}

fn (box Over[[]T]) str() string {
	$if T is int {
		$compile_error('not needed')
	}
	return 'over ${box.val}'
}

fn (box OverInts) str[T]() string {
	return 'OverInts ${box.val[0]}'
}

fn (values Ints) str[T]() string {
	return 'ints ${values[0]} ${typeof[T]().name}'
}

fn (p Parser[T]) str[T]() string {
	return 'parser ${typeof[T]().name}'
}

struct Holder {
	p Parser[int] @[required]
	i Ints
	b IntBox
}

fn new_int_parser() Parser[int] {
	return fn (input string) int {
		return input.int()
	}
}

fn main() {
	println(IntBox{3})
	println('${OverInts{[246]}}')
	println('${Ints([4])}')
	p := new_int_parser()
	println('${p}')
	println(Holder{
		p: p
		i: Ints([5])
		b: IntBox{6}
	})
}

// { dg-output-file "alias-generic-str-1.out" }
