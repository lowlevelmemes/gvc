// A closure assigned to a variable that it captures, `f = fn [f] ...`,
// captures itself, also after the variable is given another function,
// as with the official compiler.

fn main() {
	one := 1
	mut fact := fn (n int) int {
		return 1
	}
	fact = fn [one, fact] (n int) int {
		if n <= 1 {
			return one
		}
		return n * fact(n - 1)
	}
	println(fact(5))
	saved := fact
	fact = fn (n int) int {
		return 100
	}
	println(saved(4))
	println(fact(4))
	mut fib := fn (n int) int {
		return 0
	}
	fib = fn [mut fib] (n int) int {
		if n < 2 {
			return n
		}
		return fib(n - 1) + fib(n - 2)
	}
	println(fib(10))
	other := fn (n int) int {
		return n
	}
	mut g := other
	g = fn [other] (n int) int {
		return other(n) + 1
	}
	println(g(1))
}

// { dg-output-file "closure-self-capture-1.out" }
