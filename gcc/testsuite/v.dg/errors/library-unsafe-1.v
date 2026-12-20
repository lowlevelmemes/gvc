// Functions of the library that trust raw pointers, or that return null
// references for some types, are for unsafe code.
import os
import sync

struct Item {
	n int
}

fn main() {
	x := u16(5)
	println(wide_to_ansi(&x).len) // { dg-error "function 'wide_to_ansi' must be called from an 'unsafe' block" }
	println(os.fileno(voidptr(&x))) // { dg-error "function 'fileno' must be called from an 'unsafe' block" }
	p := vcalloc_heap(0) // { dg-error "function 'vcalloc_heap' must be called from an 'unsafe' block" }
	mut ch := sync.new_channel[int](1)
	ch.push(&x) // { dg-error "method 'Channel.push' must be called from an 'unsafe' block" }
	mut refs := sync.new_map[string, &Item]()
	a, _ := refs.load('x') // { dg-error "'load' may return a null reference here, so that it must be called from an 'unsafe' block" }
	b, found := unsafe { refs.load('x') }
	mut nums := sync.new_map[string, int]()
	c, _ := nums.load('x')
	println('${voidptr(p)} ${voidptr(a)} ${voidptr(b)} ${found} ${c}')
}
