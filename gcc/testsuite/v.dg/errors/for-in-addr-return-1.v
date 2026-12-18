// As with the official compiler, the address of an immutable variable that
// a `for ... in` binds is returned only in unsafe code.
fn loop_addr(items []int) &int {
	for v in items {
		if v == 2 {
			return &v // { dg-error "'v' cannot be returned outside 'unsafe' blocks" }
		}
	}
	return unsafe { nil }
}

fn key_addr(m map[string]int) &string {
	for k, _ in m {
		return &k // { dg-error "'k' cannot be returned outside 'unsafe' blocks" }
	}
	return unsafe { nil }
}

fn mut_ok(mut items []int) &int {
	for mut v in items {
		return &v
	}
	return unsafe { nil }
}

fn unsafe_ok(items []int) &int {
	for v in items {
		return unsafe { &v }
	}
	return unsafe { nil }
}

fn other_ok() &int {
	x := 3
	return &x
}

fn main() {
	mut a := [1, 2]
	println(*mut_ok(mut a))
	println(*other_ok())
	println(isnil(unsafe_ok(a)))
	println(isnil(loop_addr(a)))
	println(isnil(key_addr({
		'a': 1
	})))
}
