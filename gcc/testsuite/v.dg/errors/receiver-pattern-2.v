// Methods of structured receiver patterns and of concrete receivers are
// only for the receivers that they match, and a pattern binds no voidptr.
struct Expect[T] {
	value T
}

fn (e Expect[[]T]) first() string {
	return 'pattern'
}

fn (e Expect[[]int]) only() string {
	return 'concrete'
}

fn (e Expect[map[K]K]) same() string {
	return 'same'
}

fn main() {
	_ := Expect[int]{}.first() // { dg-error "has no method" }
	_ := Expect[[]string]{}.only() // { dg-error "has no method" }
	_ := Expect[map[string]int]{}.same() // { dg-error "has no method" }
	_ := Expect[[]voidptr]{}.first() // { dg-error "cannot bind .voidptr. to a generic receiver pattern" }
}
