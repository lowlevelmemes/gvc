// As with the official compiler, an array or map literal takes its type
// from the option or the result that it is the payload of, also in casts,
// where only an empty array literal stays without one.
fn res_array() ![]string {
	return []
}

fn opt_array() ?[]int {
	return []
}

fn res_map() !map[string]int {
	return {}
}

fn opt_map() ?map[string]string {
	return {}
}

fn main() {
	a := res_array() or { ['failed'] }
	b := opt_array() or { [-1] }
	c := res_map() or { {'failed': 1} }
	d := opt_map() or { {'none': ''} }
	println('${a.len} ${b.len} ${c.len} ${d.len}')
	println(typeof(a).name)
	println(typeof(c).name)
	mut e := ?[]f64(none)
	println(e)
	e = []
	println(e)
	mut m := ?map[int]bool({})
	println(m)
	m = none
	println(m)
	n := ?[]u8([1, 2])
	println(typeof(n).name)
	println(n)
	o := ?map[string]u8({
		'a': 1
	})
	println(typeof(o).name)
	println(o)
}

// { dg-output-file "empty-lit-result-1.out" }
