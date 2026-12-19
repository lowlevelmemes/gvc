// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// Instances of generic structs compare by their fields with `!=`, and
// instances of generic aliases use no operators of theirs.
struct Plain {
	a int
	b int
}

fn (x Plain) == (y Plain) bool {
	return x.a == y.a
}

struct Gen[T] {
	a T
	b T
}

fn (x Gen[T]) == (y Gen[T]) bool {
	return x.a == y.a
}

fn (x Gen[T]) < (y Gen[T]) bool {
	return x.b < y.b
}

fn (x Gen[T]) + (y Gen[T]) Gen[T] {
	return Gen[T]{x.a + y.a, 100}
}

type MapOf[T] = map[string]T

fn (a MapOf[int]) == (b MapOf[int]) bool {
	return a.len == b.len
}

fn same[T](x Gen[T], y Gen[T]) bool {
	return x == y
}

fn main() {
	println(Plain{1, 2} == Plain{1, 3})
	p := Gen[int]{1, 2}
	q := Gen[int]{1, 3}
	println('${p == q} ${p != q} ${p < q} ${p > q} ${p <= q}')
	println(same(p, q))
	println(p + q)
	println([p] == [q])
	a := MapOf[int]({
		'a': 1
	})
	b := MapOf[int]({
		'b': 1
	})
	println('${a == b} ${a != b}')
	println([Plain{1, 2}] == [Plain{1, 3}])
}

// { dg-output-file "strict-generic-ops-1.out" }
