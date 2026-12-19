// { dg-do run }
// A match branch of several types is one for each of them.
interface Number {}

type Value = []u8 | f64 | i64 | int | string

struct Parent {
	name string
}

fn (p Parent) hello() string {
	return 'hello ${p.name}'
}

struct A {
	Parent
	n int = 1
}

struct B {
	Parent
	n int = 2
}

type Items = []A | []B

type Refs = []&A | []&B

fn describe(v Value) string {
	match v {
		int, i64, []u8 {
			s := sizeof(v)
			x := v
			return 'size ${s} ${x} ${typeof(x).name}'
		}
		f64, string {
			x := v
			return 'other ${x}'
		}
	}
}

fn twice(v Number) int {
	return match v {
		int, i64, u8 { int(v) * 2 }
		else { -1 }
	}
}

fn each(mut t Items) {
	match mut t {
		[]A, []B {
			println('${t.len} ${t[0].name} ${t.any(it.n > 1)}')
			for v in t {
				println('${v.n} ${v.name} ${v.hello()}')
			}
		}
	}
}

fn first(t Refs) string {
	return match t {
		[]&A, []&B { t[0].name }
	}
}

fn total(vs []Value) f64 {
	mut sum := 0.0
	for v in vs {
		match v {
			int, i64, f64 { sum += f64(v) }
			else {}
		}
	}
	return sum
}

fn main() {
	println(describe(1))
	println(describe(i64(2)))
	println(describe([u8(1), 2]))
	println(describe(1.5))
	println(describe('s'))
	println('${twice(21)} ${twice(i64(4))} ${twice(u8(5))} ${twice('x')}')
	mut a := Items([A{
		name: 'a'
	}])
	mut b := Items([B{
		name: 'b'
	}, B{
		name: 'c'
	}])
	each(mut a)
	each(mut b)
	println(first([&A{
		name: 'ra'
	}]))
	println(total([Value(1), Value(2.5), Value('x'), Value(i64(4))]))
}

// { dg-output-file "match-multi-type-1.out" }
