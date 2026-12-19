// As V's documentation has it, an array or a map literal compared with
// `==` or `!=` takes the element or value type of the other operand, on
// either side of the comparison, also where that operand propagates.
struct Values {
	items  []i32
	counts map[string]i32
}

fn values() !Values {
	return Values{
		items:  [i32(1), 2]
		counts: {
			'a': i32(1)
		}
	}
}

fn maybe() ?Values {
	return values() or { return none }
}

fn record(mut order []int, marker int) i32 {
	order << marker
	return 1
}

fn collection(mut order []int) ![]i32 {
	order << 2
	return [i32(1)]
}

fn main() {
	println([1, 2] == values()!.items)
	println([1, 3] != values()!.items)
	println([1, 2] == maybe()?.items)
	println({
		'a': 1
	} == values()!.counts)
	v := values()!
	println({
		'a': 2
	} == v.counts)
	mut order := []int{}
	println([record(mut order, 1)] == collection(mut order)!)
	println(order)
}

// { dg-output-file "cmp-lit-left-1.out" }
