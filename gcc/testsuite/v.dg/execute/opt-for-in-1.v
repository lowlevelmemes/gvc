// As with the official compiler, an option of a collection gives the
// elements of the array that it holds, and none nothing.
fn words(arr ?[]string) {
	for i, w in arr {
		println('${i} ${w}')
	}
}

fn fixed(a ?[3]int) int {
	mut total := 0
	for v in a {
		total += v
	}
	return total
}

fn first() ?[]int {
	return [4, 5]
}

fn main() {
	words(['a', 'b'])
	words(none)
	println(fixed([1, 2, 3]!))
	println(fixed(none))
	for v in first() {
		if v == 5 {
			break
		}
		println(v)
	}
}

// { dg-output-file "opt-for-in-1.out" }
