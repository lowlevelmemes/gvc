// Shared arguments of generic functions give them their type arguments
// without a lock, as V documents for functions in general.
fn set[K, V](shared m map[K]V, k K, v V) {
	m[k] = v
}

fn get[K, V](shared m map[K]V, k K) V {
	return m[k]
}

fn total[T](shared a []T) T {
	mut t := T{}
	rlock a {
		for x in a {
			t += x
		}
	}
	return t
}

fn main() {
	shared ints := map[string]int{}
	set(shared ints, 'a', 1)
	set(shared ints, 'b', 2)
	println(get(shared ints, 'a') + get(shared ints, 'b'))
	shared arr := [1, 2, 3]
	println(total(shared arr))
	println(ints.len)
}

// { dg-output-file "shared-generic-arg-1.out" }
