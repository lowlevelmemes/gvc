// Generic function literals, `fn [captures] [T](...)` and `fn [T](...)`:
// their type parameters are those of the function type that is expected,
// or of the generic function they are written in; and the type
// parameters of a generic callee are inferred from function literals and
// lambdas passed to it.
module main

struct Table {
	name string
}

type Conv[T] = fn (s string) !T

fn find_first[T](items []T, pred fn (T) bool) ?T {
	for it in items {
		if pred(it) {
			return it
		}
	}
	return none
}

fn mymap[T, R](input []T, f fn (T) R) []R {
	mut out := []R{}
	for x in input {
		out << f(x)
	}
	return out
}

fn parse[T](s string, conv Conv[T]) ![]T {
	mut out := []T{}
	for part in s.split(',') {
		out << conv[T](part)!
	}
	return out
}

fn vectorize[T](op fn (T) T) fn ([]T) []T {
	return fn [op] [T](values []T) []T {
		mut out := []T{len: values.len}
		for i in 0 .. values.len {
			out[i] = op(values[i])
		}
		return out
	}
}

fn wrap[T](v T) T {
	f := fn [v] [T]() T {
		return v
	}
	g := fn [T](x T) T {
		return x
	}
	println(g(v))
	return f[T]()
}

fn run[T](make fn () T) T {
	return make()
}

fn twice[T](v T) []T {
	return [run(fn [v] [T]() T {
		return v
	}), v]
}

fn compare(cmp fn (&Table, &Table) bool, a &Table, b &Table) bool {
	return cmp(a, b)
}

fn add_one(x int) int {
	return x + 1
}

fn main() {
	tables := [Table{'users'}, Table{'posts'}]
	t := find_first(tables, fn [T](table T) bool {
		return table.name == 'posts'
	}) or { panic('missing') }
	println(t.name)
	println(compare(fn [T](x &T, y &T) bool {
		return x.name == y.name
	}, &tables[0], &tables[0]))
	println(mymap([1, 2, 3], fn (i int) string {
		return 'n${i}'
	}))
	println(mymap([1, 2, 3], |x| x * x))
	println(mymap([1, 2, 3], |x| u16(x + 1)))
	println(parse[int]('1,2,3', fn [T](s string) !int {
		return s.int()
	})!)
	println(vectorize(add_one)([1, 2, 3]))
	println(wrap(3))
	println(wrap('s'))
	println(twice(1.5))
}

// { dg-do run }
// { dg-output-file "fn-lit-generic-1.out" }
