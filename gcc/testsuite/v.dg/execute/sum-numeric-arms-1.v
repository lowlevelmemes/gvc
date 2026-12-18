// { dg-do run }
// { dg-output-file "sum-numeric-arms-1.out" }

struct IntField {
	n int
}

type Value = int | f64 | string

fn give_int() int {
	return 5
}

fn generic_arm[T](n T, k int) Value {
	return match k {
		0 { n }
		else { 2.5 }
	}
}

fn main() {
	// The integers of a match expression of numbers, one of them a float,
	// for a sum with an f64 promote to f64, but in the value a function
	// returns, and in an if expression.
	a := IntField{5}
	for k in 1 .. 3 {
		mut values := map[string]Value{}
		values['selector'] = match k {
			1 { a.n }
			else { 2.5 }
		}
		values['call'] = match k {
			1 { give_int() }
			else { f64(1) }
		}
		values['local'] = match k {
			1 {
				x := 4
				x
			}
			else {
				y := 2.5
				y
			}
		}
		values['nested'] = match k {
			1 {
				match k {
					1 { 1 }
					else { a.n }
				}
			}
			else {
				2.5
			}
		}
		values['if'] = if k == 1 { a.n } else { 0.5 }
		for key in ['selector', 'call', 'local', 'nested', 'if'] {
			v := values[key] or { panic('missing') }
			println('${k} ${key} ${v.type_name()} ${v}')
		}
	}
	println(generic_arm[int](5, 0).type_name())
	// Without a float, or a sum with an f64, they do not.
	k := 1
	b := Value(match k {
		1 { a.n }
		else { 3 }
	})
	println(b.type_name())
}
