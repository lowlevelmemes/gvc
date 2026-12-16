fn sqr(n int) int {
	return n * n
}

fn cube(n int) int {
	return n * n * n
}

fn run(value int, op fn (int) int) int {
	return op(value)
}

fn new_counter() fn () int {
	mut i := 0
	return fn [mut i] () int {
		i++
		return i
	}
}

type Filter = fn (string) string

fn filter(s string, f Filter) string {
	return f(s)
}

fn uppercase(s string) string {
	return s.to_upper()
}

fn f(cb fn (a int) int) int {
	return cb(10)
}

fn sum(a ...int) int {
	mut total := 0
	for x in a {
		total += x
	}
	return total
}

fn main() {
	println(run(5, sqr))
	double_fn := fn (n int) int {
		return n + n
	}
	println(run(5, double_fn))
	res := run(5, fn (n int) int {
		return n + n
	})
	println(res)
	fns := [sqr, cube]
	println(fns[0](10))
	fns_map := {
		'sqr':  sqr
		'cube': cube
	}
	println(fns_map['cube'](2))
	my_int := 1
	my_closure := fn [my_int] () {
		println(my_int)
	}
	my_closure()
	mut i := 1
	func := fn [i] () int {
		return i
	}
	println(func() == 1)
	i = 123
	println(func() == 1)
	c := new_counter()
	println(c())
	println(c())
	println(c())
	mut x := 0
	mut ref := &x
	print_counter := fn [ref] () {
		println(*ref)
	}
	print_counter()
	x = 10
	print_counter()
	println(filter('Hello world', uppercase))
	my_filter := Filter(uppercase)
	println(filter('Hello world', my_filter))
	println(filter('Hello world', fn (s string) string {
		return s.to_upper()
	}))
	mut a := [1, 2, 3]
	a.sort(|x2, y2| x2 > y2)
	println(a)
	println(a.map(|v| v * 10))
	println(f(|v| v + 4))
	println(sum())
	println(sum(1))
	println(sum(2, 3))
	arr := [2, 3, 4]
	println(sum(...arr))
	factor := 3
	println([1, 2].map(|v| v * factor))
}

// { dg-do run }
// { dg-output-file "closures.out" }
