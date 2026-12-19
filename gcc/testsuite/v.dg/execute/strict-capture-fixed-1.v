// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// Closures share the fixed arrays, only, that they capture with `mut`.
struct Pt {
mut:
	x int
	a [2]int
}

struct Holder {
mut:
	a [3]int
}

fn main() {
	mut f := [1, 2, 3]!
	g := fn [mut f] () int {
		f[0]++
		return f[0]
	}
	println('${g()} ${g()} ${f}')
	f[0] = 10
	println('${g()} ${f}')
	mut p := Pt{ x: 1 }
	h := fn [mut p] () int {
		p.x++
		p.a[0]++
		return p.x * 10 + p.a[0]
	}
	println('${h()} ${h()} ${p.x} ${p.a}')
	mut arr := [1, 2]
	i := fn [mut arr] () int {
		arr[0]++
		return arr[0]
	}
	println('${i()} ${i()} ${arr}')
	mut n := 1
	j := fn [mut n] () int {
		n++
		return n
	}
	println('${j()} ${j()} ${n}')
	k := fn [f] () int {
		return f[0]
	}
	f[0] = 99
	println('${k()} ${f[0]}')
	mut m := {
		'a': 1
	}
	l := fn [mut m] () int {
		m['b'] = 2
		return m.len
	}
	println('${l()} ${m.len}')
	mut ff := [[1, 2]!, [3, 4]!]!
	q := fn [mut ff] () int {
		ff[1][0]++
		return ff[1][0]
	}
	println('${q()} ${q()} ${ff}')
}

// { dg-output-file "strict-capture-fixed-1.out" }
