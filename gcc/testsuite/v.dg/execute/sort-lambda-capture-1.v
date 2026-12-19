// As with the official compiler, the condition of a sort by a lambda may
// use the variables of the function, as the parameters of an enclosing
// lambda, which the parameters of a nested lambda shadow.
struct Item {
	id int
}

fn groups() [][]Item {
	return [
		[Item{7}, Item{3}],
		[Item{8}, Item{1}],
		[Item{9}, Item{2}],
	]
}

fn main() {
	gs := groups()
	a1 := gs.sorted(|a, b| a.sorted(|a, y| a.id < y.id && b.len > 0)[0].id < b.sorted(|x, b| x.id < b.id && a.len > 0)[0].id)
	println(a1.map(it.map(it.id)))
	a2 := gs.sorted(|left, right| left.sorted(|a, b| a.id < b.id && right.len > 0)[0].id < right.sorted(|a, b| a.id < b.id && left.len > 0)[0].id)
	println(a2.map(it.map(it.id)))
	pivot := 5
	mut nums := [9, 1, 7, 3, 5, 6]
	nums.sort(|x, y| ((x > pivot) != (y > pivot) && x > pivot) || ((x > pivot) == (y > pivot) && x < y))
	println(nums)
	mut weights := {
		'a': 3
		'b': 1
		'c': 2
	}
	keys := ['a', 'b', 'c'].sorted(|p, q| weights[p] < weights[q])
	println(keys)
	weights['a'] = 0
	println(['a', 'b', 'c'].sorted(|p, q| weights[p] < weights[q]))
	mut fixed := [3, 1, 2]!
	desc := true
	fixed.sort(|x, y| if desc { x > y } else { x < y })
	println(fixed)
}

// { dg-output-file "sort-lambda-capture-1.out" }
