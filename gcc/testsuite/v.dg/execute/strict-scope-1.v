// The official compiler lets an unsafe block in another declare the names of
// the one around it, and checks no propagation in types in generic functions.
struct Tag {
	id string
}

struct Memo[T] {
	f fn () !T = unsafe { nil }
}

fn (m Memo[T]) get() !T {
	return m.f()!
}

fn memo[T](f fn () !T) Memo[T] {
	return Memo[T]{f}
}

fn build[A](app A) int {
	count := memo(fn [app] [A]() !typeof(app.len) {
		return app.len
	})
	doubled := memo(fn [count] () !typeof(count.get()! * 2) {
		return count.get()! * 2
	})
	return doubled.get() or { 0 }
}

fn main() {
	empty := ?&Tag(none)
	mut seen := []int{}
	assert empty == unsafe {
		depth := 1
		seen << depth
		unsafe {
			depth := 2
			seen << depth
			nil
		}
	}
	depth := 3
	println('${depth} ${seen}')
	println(build('four'))
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "strict-scope-1.out" }
