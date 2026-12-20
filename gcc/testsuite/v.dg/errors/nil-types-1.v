// What is no pointer is never nil, in unsafe code either, as the zero value of
// a channel, a thread or a map is none that can be used.
// { dg-do compile }

interface Shape {
	x int
}

struct View {
	x int
}

fn f(c chan int) {
}

fn g(s Shape) {
}

fn h(m map[string]int) {
}

fn one[T](x T) {
}

fn cmp(s Shape, c chan int, n int, p &View) {
	println(s == unsafe { nil }) // { dg-error "cannot compare with 'nil' because 'Shape' is not a pointer" }
	println(c == unsafe { nil }) // { dg-error "cannot compare with 'nil' because 'chan int' is not a pointer" }
	println(n != unsafe { nil }) // { dg-error "cannot compare with 'nil' because 'int' is not a pointer" }
	println(p == unsafe { nil })
}

fn main() {
	f(unsafe { nil }) // { dg-error "cannot use 'voidptr' as 'chan int' in argument" }
	g(unsafe { nil }) // { dg-error "cannot use 'voidptr' as 'Shape' in argument" }
	h(unsafe { nil }) // { dg-error "cannot use 'voidptr' as 'map.string.int' in argument" }
	mut a := []&View{}
	a << unsafe { nil } // { dg-error "cannot use '<<' with 'nil'" }
	a << unsafe { &View(nil) }
	one(none) // { dg-error "cannot use 'none' as generic argument" }
}
