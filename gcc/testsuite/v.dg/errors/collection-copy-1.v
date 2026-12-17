// As the official V compiler has it, outside unsafe a map is not copied
// from a variable, and an array not into a variable that is assigned it,
// as the copy would share the storage of the original; neither is a
// constant array or map given to a mutable field.
module main

const const_map = {
	'key': 4
}

const const_arr = [1, 2]

struct Foo {
mut:
	field map[string]int = const_map // { dg-error "cannot copy map: call 'clone' method \\(or use a reference\\)" }
	arr   []int
}

fn foo(mut m map[string]int) {
	m2 := m // { dg-error "cannot copy map: call 'move' or 'clone' method \\(or use a reference\\)" }
	m['foo'] = 100
	println(m2)
}

struct Holder {
	items []int
}

fn main() {
	a1 := [1, 2, 3]
	a2 := a1
	mut a3 := []int{}
	a3 = a1 // { dg-error "use 'array2 = array1.clone\\(\\)' instead of 'array2 = array1' \\(or use 'unsafe'\\)" }
	m1 := {
		'one': 1
	}
	m2 := m1 // { dg-error "cannot copy map: call 'move' or 'clone' method" }
	mut m3 := map[string]int{}
	m3 = m1 // { dg-error "cannot copy map: call 'move' or 'clone' method" }
	h := Holder{
		items: [1]
	}
	mut items := h.items // { dg-error "use 'mut array2 := array1.clone\\(\\)' instead of 'mut array2 := array1' \\(or use 'unsafe'\\)" }
	items << 2
	_ = Foo{
		field: const_map // { dg-error "cannot assign a const map to mut struct field, call 'clone' method \\(or use a reference\\)" }
		arr:   const_arr // { dg-error "cannot assign a const array to mut struct field, call 'clone' method \\(or use 'unsafe'\\)" }
	}
	unsafe {
		m3 = m1
		a3 = a1
	}
	m4 := m1.clone()
	mut m5 := m4.clone()
	m5['two'] = 2
	foo(mut m5)
	println('${a2} ${a3} ${m2} ${m3} ${items}')
}
