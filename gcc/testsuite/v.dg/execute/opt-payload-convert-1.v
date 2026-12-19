// As with the official compiler, an option or a result stored as one
// whose payload is of another type that its own converts to has its
// payload converted where it has one, and is none or keeps its error
// otherwise.
interface Named {
	name() string
}

struct Item {
	n string
}

fn (i Item) name() string {
	return i.n
}

type Sum = Item | int
type Inner = bool | int
type Outer = Inner | string

fn fixed(ok bool) ?[2]int {
	if ok {
		return [1, 2]!
	}
	return none
}

fn fixed_result(ok bool) ![2]int {
	if ok {
		return [1, 2]!
	}
	return error('no pair')
}

fn items(ok bool) ?[]Item {
	if ok {
		return [Item{'a'}, Item{'b'}]
	}
	return none
}

fn small(ok bool) ?u8 {
	if ok {
		return 200
	}
	return none
}

fn whole(ok bool) ?int {
	if ok {
		return 3
	}
	return none
}

fn inner() ?Inner {
	return Inner(7)
}

fn ints(a ?[]int) string {
	if v := a {
		return '${v} ${v.len}'
	}
	return 'none'
}

fn names(a ?[]Named) string {
	if v := a {
		return v.map(it.name()).join(',')
	}
	return 'none'
}

fn ret_fixed(ok bool) ?[]int {
	return fixed(ok)
}

fn ret_result(ok bool) ![]int {
	return fixed_result(ok)
}

fn ret_items(ok bool) ?[]Named {
	x := items(ok)
	return x
}

fn ret_small(ok bool) ?u64 {
	return small(ok)
}

fn ret_real() ?f64 {
	return whole(true)
}

fn ret_sum(ok bool) ?Sum {
	return whole(ok)
}

fn ret_outer() ?Outer {
	return inner()
}

fn slot(ok bool) (int, ?[2]int) {
	return 1, fixed(ok)
}

fn forwarded(ok bool) (int, ?[]int) {
	return slot(ok)
}

struct Target {
mut:
	pair ?[]int
	wide ?u64
}

fn main() {
	println(ints(ret_fixed(true)))
	println(ints(ret_fixed(false)))
	println(ret_result(true) or { [0] })
	ret_result(false) or { println(err) }
	println(names(ret_items(true)))
	println(names(ret_items(false)))
	println(ret_small(true) or { 0 })
	println(ret_small(false) == none)
	println(ret_real() or { 0.0 })
	println(ret_sum(true) or { Sum(Item{}) })
	println(ret_sum(false) == none)
	println(ret_outer() or { Outer('') })
	n, s := forwarded(true)
	println('${n} ${ints(s)}')
	mut t := Target{
		pair: fixed(true)
		wide: small(true)
	}
	println(ints(t.pair))
	println(t.wide or { 0 })
	t.pair = fixed(false)
	println(ints(t.pair))
	println(ints(fixed(true)))
}

// { dg-output-file "opt-payload-convert-1.out" }
