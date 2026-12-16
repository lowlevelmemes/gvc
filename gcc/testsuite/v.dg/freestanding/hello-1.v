struct Point {
	x int
	y int
}

fn (p Point) str() string {
	return '(${p.x}, ${p.y})'
}

fn main() {
	println('hello from a freestanding V program')
	mut a := []int{}
	for i in 0 .. 10 {
		a << i * i
	}
	println(a.filter(it % 2 == 0))
	mut m := map[string]int{}
	m['one'] = 1
	m['two'] = 2
	println(m)
	p := Point{3, 4}
	println('p = ${p}, len = ${'héllo'.len}, f = ${1.5 * 3}')
	s := ['a', 'b', 'c'].join('-')
	println(s.to_upper())
}

// { dg-do run { target x86_64-*-linux* } }
// { dg-options "-ffreestanding -nostdlib -static" }
// { dg-additional-sources "fs-glue.c" }
// { dg-prune-output "valid for V but not for C" }
// { dg-output-file "hello-1.out" }
