// { dg-do compile }
// Function literals that capture parameters of generic types name the type
// parameters of these.

struct Box[T] {
	v T
}

fn value[T](a T) int {
	f := fn [a] () int { // { dg-error "the type of 'a' depends on 'T'" }
		return int(sizeof(a))
	}
	return f()
}

fn list[T](mut a []T) int {
	f := fn [mut a] () int { // { dg-error "the type of 'a' depends on 'T'" }
		return a.len
	}
	return f()
}

fn function[T](a T, h fn (T) int) int {
	f := fn [h] () int { // { dg-error "the type of 'h' depends on 'T'" }
		return 1
	}
	return f() + h(a)
}

fn (b Box[T]) method() int {
	f := fn [b] () int { // { dg-error "the type of 'b' depends on 'T'" }
		return int(sizeof(b))
	}
	return f()
}

fn named[T](a T, n int) int {
	f := fn [a] [T] () int {
		g := fn [a] () int {
			return int(sizeof(a))
		}
		return g()
	}
	c := a
	h := fn [c, n] () int {
		return int(sizeof(c)) + n
	}
	return f() + h()
}

fn main() {
	mut q := [1]
	println(value(1))
	println(list(mut q))
	println(function(1, fn (x int) int {
		return x
	}))
	println(Box[int]{}.method())
	println(named(1, 2))
}
