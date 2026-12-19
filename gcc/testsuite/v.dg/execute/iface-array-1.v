// { dg-do run }
// As with the official compiler, arrays and strings implement interfaces that
// declare fields of theirs, arrays where they are cast or returned.

interface HasLen {
	len int
}

interface Source {
	element_size int
	data         voidptr
	offset       int
	len          int
	cap          int
	flags        ArrayFlags
}

interface Text {
	len int
	to_upper() string
}

type Name = string

fn size(h HasLen) int {
	return h.len
}

fn made() HasLen {
	return [1]
}

fn main() {
	a := ['a']
	h := HasLen(a)
	println(h.len)
	if h is []string {
		println(h)
	}
	println(h)
	println(HasLen('abc'))
	println(size('abc'))
	println(size(Name('abcd')))
	println(made().len)
	runes := []rune{len: 1}
	s := Source(runes)
	println(s.element_size == runes.element_size)
	println(s.data == runes.data)
	println(s.offset == runes.offset)
	println(s.cap == runes.cap)
	println(s.flags == runes.flags)
	t := Text('abc')
	println(t.to_upper())
	mut x := [1]
	y := HasLen(x)
	x << 2
	println(y.len)
	mut all := []HasLen{}
	all << 'abc'
	all << HasLen([1, 2])
	println(all.map(it.len))
}

// { dg-output-file "iface-array-1.out" }
