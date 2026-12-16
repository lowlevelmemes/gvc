fn compare[T](a T, b T) int {
	if a < b {
		return -1
	}
	if a > b {
		return 1
	}
	return 0
}

struct Box[T] {
	value T
}

fn (b Box[T]) get() T {
	return b.value
}

fn wrap[U](v U) Box[U] {
	return Box[U]{
		value: v
	}
}

struct Stack[T] {
mut:
	items []T
}

fn (mut s Stack[T]) push(x T) {
	s.items << x
}

fn (mut s Stack[T]) pop() ?T {
	if s.items.len == 0 {
		return none
	}
	return s.items.pop()
}

fn sum_all[T](xs []T) T {
	mut total := T(0)
	for x in xs {
		total += x
	}
	return total
}

fn first[T](values []T) T {
	return values[0]
}

interface Named {
	name string
}

struct Person {
	name string
	age  int
}

fn longest[T Named](a T, b T) T {
	return if a.name.len >= b.name.len { a } else { b }
}

fn map_keys[K, V](m map[K]V) []K {
	mut r := []K{}
	for k, _ in m {
		r << k
	}
	return r
}

fn main() {
	println(compare(1, 0))
	println(compare(1, 1))
	println(compare(1, 2))
	println(compare('1', '0'))
	println(compare(1.1, 1.2))
	b := Box[int]{
		value: 5
	}
	println(b.get())
	w := wrap('hi')
	println(w.get())
	println(wrap(3).value << 1)
	mut s := Stack[string]{}
	s.push('a')
	s.push('b')
	println(s.pop() or { 'empty' })
	println(s.pop() or { 'empty' })
	println(s.pop() or { 'empty' })
	println(sum_all([1, 2, 3]))
	println(sum_all([1.5, 2.5]))
	println(first([7, 8]))
	println(first(['x']))
	println(longest(Person{ name: 'ana' }, Person{ name: 'leonor' }).name)
	println(map_keys({
		'a': 1
		'b': 2
	}))
	println(compare[int](3, 4))
}

// { dg-do run }
// { dg-output-file "generics.out" }
