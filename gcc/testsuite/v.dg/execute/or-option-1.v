// As with the official compiler, an or block where an option of its
// payload is expected may give none or an option, and the expression is
// that option.
module main

struct Holder {
mut:
	item ?int
}

fn res(fail bool) !int {
	if fail {
		return error('failed')
	}
	return 7
}

fn opt(fail bool) ?int {
	if fail {
		return none
	}
	return 8
}

fn lookup(m map[string]int, k string) ?int {
	return m[k] or { none }
}

fn keep(fail bool) ?int {
	return opt(fail) or { none }
}

fn accepts(o ?int) bool {
	return o == none
}

fn main() {
	println(lookup({
		'a': 1
	}, 'a'))
	println(lookup({
		'a': 1
	}, 'b'))
	println(keep(false))
	println(keep(true))
	mut v := ?int(99)
	v = res(true) or { none }
	println(v)
	v = res(false) or { none }
	println(v)
	v = res(true) or { ?int(13) }
	println(v)
	mut h := Holder{}
	h.item = res(false) or { none }
	println(h.item)
	a := []int{}
	println(?int(a[0] or { none }))
	println(accepts(a[0] or { none }))
	w := res(true) or {
		println(err.msg())
		5
	}
	println(w)
}

// { dg-do run }
// { dg-output "Option\\(1\\)(\r\n|\n|\r)Option\\(none\\)(\r\n|\n|\r)Option\\(8\\)(\r\n|\n|\r)Option\\(none\\)(\r\n|\n|\r)Option\\(none\\)(\r\n|\n|\r)Option\\(7\\)(\r\n|\n|\r)Option\\(13\\)(\r\n|\n|\r)Option\\(7\\)(\r\n|\n|\r)Option\\(none\\)(\r\n|\n|\r)true(\r\n|\n|\r)failed(\r\n|\n|\r)5" }
