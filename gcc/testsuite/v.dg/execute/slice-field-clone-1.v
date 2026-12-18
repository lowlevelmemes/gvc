// { dg-do run }
// { dg-output-file "slice-field-clone-1.out" }

struct MutField {
mut:
	items []int
}

struct ImmField {
	items []int
}

struct Nested {
mut:
	rows [][]int
}

fn main() {
	// A slice in a mutable field is a copy.
	values := [0, 1, 2, 3]
	mut a := MutField{
		items: values[1..3]
	}
	a.items[0] = 9
	println(a.items)
	println(values)
	// So is a slice of a mutable array in any field.
	mut mv := [0, 1, 2, 3]
	b := ImmField{
		items: mv[1..3]
	}
	mv[1] = 9
	println(b.items)
	// With its nested arrays.
	rows := [[1, 2], [3, 4], [5, 6]]
	mut n := Nested{
		rows: rows[1..]
	}
	n.rows[0][0] = 9
	println(n.rows)
	println(rows)
	mut sl := rows[1..]
	sl[1] << 7
	println(sl)
	println(rows)
	// Unless unsafe code asks for the shared storage.
	mut c := MutField{
		items: unsafe { mv[1..3] }
	}
	c.items[0] = 7
	println(mv)
	// Or neither is mutable.
	d := ImmField{
		items: values[..2]
	}
	println(d.items)
}
