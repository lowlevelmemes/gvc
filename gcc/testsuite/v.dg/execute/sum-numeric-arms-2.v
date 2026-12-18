// { dg-do run }
// { dg-output-file "sum-numeric-arms-2.out" }

// Where the integers of a match of numbers for a sum with an f64 promote,
// as with the official compiler: but in the value a function returns.
type Value = int | f64 | string

struct H {
	v Value
}

fn ret(k int) Value {
	n := 5
	return match k {
		0 { n }
		else { 2.5 }
	}
}

fn ret_lit(k int) Value {
	return match k {
		0 { 5 }
		else { 2.5 }
	}
}

fn take(v Value) string {
	return v.type_name()
}

fn main() {
	n := 5
	k := 0
	println(ret(0).type_name())
	println(ret_lit(0).type_name())
	mut x := Value(0)
	x = match k {
		0 { n }
		else { 2.5 }
	}
	println(x.type_name())
	h := H{
		v: match k {
			0 { n }
			else { 2.5 }
		}
	}
	println(h.v.type_name())
	println(take(match k {
		0 { n }
		else { 2.5 }
	}))
	mut arr := []Value{}
	arr << match k {
		0 { n }
		else { 2.5 }
	}
	println(arr[0].type_name())
	mut m := map[int]Value{}
	m[0] = match k {
		0 { n }
		else { 2.5 }
	}
	println(m[0] or { 0 }.type_name())
}
