// Parameters named `shared`, which their type follows.
// { dg-do run }
// { dg-output-file "shared-name-2.out" }

struct Memo {
	a int
	b []int
}

struct Num {
	v int
}

type Cb = fn (shared &Memo) int

fn f(shared &Memo) Memo {
	println(shared.a)
	x := shared.a + 1
	return Memo{
		a: shared.a + x
		b: shared.b
	}
}

fn second(x int, shared &Memo) int {
	return shared.a + x
}

fn (t Num) first(shared &Memo, n int) int {
	return t.v + shared.a + n
}

fn value(shared Memo) int {
	return shared.a
}

fn number(shared int) int {
	return shared + 1
}

fn list(shared []int) int {
	return shared.len
}

fn table(shared map[string]int) int {
	return shared['a']
}

fn maybe(shared ?int) int {
	return shared or { 7 }
}

fn apply(a int, shared fn (int) int) int {
	return shared(a)
}

fn run(cb fn (shared &Memo) int, shared &Memo) int {
	return cb(shared)
}

fn main() {
	m := &Memo{3, [1]}
	println(f(m))
	println('${second(1, m)} ${Num{4}.first(m, 4)} ${value(Memo{5, []})}')
	println('${number(3)} ${list([3])} ${maybe(none)}')
	println(table({
		'a': 4
	}))
	println(apply(3, fn (x int) int {
		return x * 2
	}))
	g := fn (shared &Memo) int {
		return shared.a
	}
	println(run(g, m))
	c := Cb(g)
	println(c(m))
	shared := 4
	println('${shared} ${shared + 1} ${shared:03}')
}
