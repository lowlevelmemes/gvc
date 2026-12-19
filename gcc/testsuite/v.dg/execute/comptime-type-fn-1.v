// { dg-do run }
// Compile-time functions that return types, as V's documentation has them.

@[comptime]
fn rec(names []string) type {
	mut s := $struct()
	for name in names {
		s.add_field(name, int)
	}
	return s
}

@[comptime]
fn point[T]() type {
	return struct {
		x T
		y T
	}
}

@[comptime]
fn pick(n int) type {
	mut i := 0
	for i < 3 {
		i++
	}
	total := helper(n) + i
	match total {
		4 { return u16 }
		5 { return string }
		else { return bool }
	}
}

fn helper(n int) int {
	mut r := 0
	for k in 0 .. n {
		r += k + 1
	}
	return r
}

type Pair = $comptime(rec(['a', 'b']))
type P = $comptime(point[u8]())
type One = $comptime(pick(1))
type Two = $comptime(pick(2))

fn arg(x $comptime(pick(1))) int {
	return int(x) + 1
}

fn main() {
	p := Pair{
		a: 1
		b: 2
	}
	println(p)
	println(typeof(p).name)
	q := P{
		x: 1
		y: 2
	}
	println(q)
	println(typeof(q).name)
	println(sizeof(P))
	println(typeof[One]().name)
	println(One(3))
	println(arg(3))
	println(typeof[Two]().name)
	$for f in Pair.fields {
		println('${f.name} ${typeof(f.typ).name}')
	}
	println(P{} == P{})
}

// { dg-output-file "comptime-type-fn-1.out" }
