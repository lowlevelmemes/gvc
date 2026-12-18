// As with the official compiler, a field holding a reference to a function
// or an option of one that a condition narrows is called as the function.
struct Animal {
	age fn (p int) int = unsafe { nil }
}

struct Duck {
	age &fn (p int) int = unsafe { nil }
}

struct Holder {
	func ?fn (voidptr) bool
}

fn check(p voidptr) bool {
	return p != unsafe { nil }
}

fn main() {
	animal := Animal{
		age: fn (x int) int {
			return x + 4
		}
	}
	duck := Duck{
		age: &animal.age
	}
	println(duck.age(1))
	h := Holder{
		func: check
	}
	if h.func != none {
		println(h.func(&h))
	}
}

// { dg-do run }
// { dg-output "5(\r\n|\n|\r)true" }
