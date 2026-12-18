// Arguments are evaluated from left to right: an argument is read before
// a later one changes what it reads, but for what is passed by reference.
fn digits(a int, b int, c int) int {
	return a * 100 + b * 10 + c
}

struct Counter {
mut:
	n int
}

fn bump(mut c Counter) int {
	c.n++
	return c.n
}

fn bump_first(mut a []int) int {
	a[0]++
	return a[0]
}

struct Log {
mut:
	calls []string
}

fn (mut l Log) num(name string, n int) int {
	l.calls << name
	return n
}

struct Box {
mut:
	v int
}

fn read_copy(b Box, extra int) int {
	return b.v + extra
}

fn read_ref(b &Box, extra int) int {
	return b.v + extra
}

fn change(mut b Box) int {
	b.v = 42
	return 0
}

fn three(a int, b int, c int) int {
	return a + b + c
}

fn main() {
	mut c := Counter{
		n: 1
	}
	println(digits(c.n, bump(mut c), c.n))
	mut arr := [5, 6]
	println(digits(arr[0], bump_first(mut arr), arr[0]))
	mut l := Log{}
	println(three(l.num('a', 1), l.num('b', 2), l.num('c', 3)))
	println(l.calls)
	cond := true
	mut b := Box{
		v: 1
	}
	println(read_copy(b, if cond { change(mut b) } else { 0 }))
	b.v = 1
	println(read_ref(b, if cond { change(mut b) } else { 0 }))
}

// { dg-do run }
// { dg-output "122(\r\n|\n|\r)566(\r\n|\n|\r)6(\r\n|\n|\r)\\\['a', 'b', 'c'\\\](\r\n|\n|\r)1(\r\n|\n|\r)42" }
