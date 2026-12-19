// As with the official compiler, `shared` names a variable or a field
// where what follows it cannot be what is shared.
struct S {
	shared int
}

fn twice(x int) int {
	return x * 2
}

fn main() {
	shared := 3
	println(shared + 1)
	s := S{
		shared: 4
	}
	println(s.shared)
	x := [shared, 5]
	println(x)
	y := shared * 2
	println(y)
	println(shared)
	println(twice(shared))
	shared m := map[string]int{}
	lock m {
		m['a'] = shared
	}
	rlock m {
		println(m)
	}
}

// { dg-output-file "shared-name-1.out" }
