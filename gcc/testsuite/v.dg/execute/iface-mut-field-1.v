// An interface with mutable fields refers to the variable, the field or
// the element that it is made from, but for a dereferenced reference, as
// with the official compiler; the variables that it may refer to live on
// the heap.
module main

interface II {
mut:
	f int
}

struct AA {
mut:
	f int
}

struct Holder {
mut:
	a AA
}

fn conv(mut a AA) II {
	return II(a)
}

fn make() II {
	mut a := AA{}
	i := II(a)
	a.f = 5
	return i
}

fn smash() int {
	mut x := [64]int{}
	for i in 0 .. 64 {
		x[i] = 0x41414141
	}
	return x[7]
}

fn main() {
	mut a1 := AA{}
	mut i1 := II(a1)
	a1.f = 1
	println('cast: ${i1.f}')
	i1.f = 2
	println('back: ${a1.f}')
	mut a2 := AA{}
	mut arr := []II{}
	arr << a2
	a2.f = 3
	println('append: ${arr[0].f}')
	mut h := Holder{}
	i3 := II(h.a)
	h.a.f = 4
	println('field: ${i3.f}')
	mut elems := [AA{}]
	i4 := II(elems[0])
	elems[0].f = 5
	println('element: ${i4.f}')
	mut a5 := AA{}
	i5 := conv(mut a5)
	a5.f = 6
	println('mut param: ${i5.f}')
	mut p := &AA{}
	i6 := II(*p)
	p.f = 7
	println('deref: ${i6.f}')
	i7 := make()
	smash()
	println('escaped: ${i7.f}')
}

// { dg-do run }
// { dg-output-file "iface-mut-field-1.out" }
