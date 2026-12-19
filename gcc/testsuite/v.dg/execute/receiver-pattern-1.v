// Methods of the same name for a plain generic receiver, structured
// receiver patterns and concrete receivers: the concrete receiver first,
// then a pattern that the receiver matches, then the plain one.
struct Expect[T] {
	value T
}

struct Pair[T, U] {
	a T
	b U
}

type IntList = Expect[[]int]

fn (e Expect[T]) name() string {
	return 'plain'
}

fn (e Expect[[]int]) name() string {
	return 'concrete []int'
}

fn (e Expect[[]string]) name() string {
	return 'concrete []string'
}

fn (e Expect[[]T]) name() string {
	return 'pattern []T ${e.value.len}'
}

fn (e Expect[map[K]V]) name() string {
	return 'pattern map ${e.value.len}'
}

fn (e Expect[[]T]) pick[U](extra U) string {
	return 'pattern ${extra}'
}

fn (e Expect[[]int]) pick[U](extra U) string {
	return 'concrete ${extra}'
}

fn (p Pair[T, []U]) kind[V](marker V) string {
	return 'pattern ${marker}'
}

fn (p Pair[int, []string]) kind[V](marker V) string {
	return 'concrete ${marker}'
}

fn (e Expect[map[K]V]) get_or(key K, value V) V {
	return e.value[key] or { value }
}

fn main() {
	println(Expect[[]int]{}.name())
	println(Expect[[]string]{}.name())
	println(Expect[[]f64]{
		value: [1.5, 2.5]
	}.name())
	println(Expect[map[int]int]{}.name())
	println(Expect[int]{}.name())
	println(Expect[[2]int]{}.name())
	println(IntList{}.name())
	println(Expect[[]int]{}.pick('x'))
	println(Expect[[]int]{}.pick[int](7))
	println(Expect[[]bool]{}.pick(true))
	println(IntList{}.pick[string]('alias'))
	println(Pair[int, []string]{}.kind(1.5))
	println(Pair[int, []bool]{}.kind[string]('m'))
	println(Expect[map[string]int]{
		value: {
			'one': 1
		}
	}.get_or('one', 0))
	println(Expect[map[string]int]{}.get_or('two', -1))
}

// { dg-output-file "receiver-pattern-1.out" }
