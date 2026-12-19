// As with the official compiler, `map[K]V` written together is a map type
// among the parameters of a function type, not a parameter named `map`.
type Cb = fn ([]int, map[string]int) int

fn sum(a []int, m map[string]int) int {
	mut s := 0
	for x in a {
		s += x
	}
	for _, v in m {
		s += v
	}
	return s
}

fn apply(cb fn ([]int, map[string]int) int) int {
	return cb([1, 2], {
		'a': 3
	})
}

fn main() {
	cb := Cb(sum)
	println(cb([4], {
		'b': 5
	}))
	println(apply(sum))
}

// { dg-output-file "fn-type-map-param-1.out" }
