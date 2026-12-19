// str() of a reference shows it as printing it does, `&nil` where it is
// null.
// { dg-do run }
// { dg-output-file "ref-str-1.out" }

struct Num {
	n int
}

type Ty = Num | string
type Nums = []int

interface Sh {
	n int
}

enum Co {
	a
	b
}

struct Box {
mut:
	a []int
	t Ty
}

struct Cu {
	n int
}

fn (c Cu) str() string {
	return 'cu${c.n}'
}

fn show(t &Ty) string {
	return t.str()
}

fn num(t &Num) string {
	return t.str()
}

fn cu(t &Cu) string {
	return t.str()
}

fn sh(t &Sh) string {
	return t.str()
}

fn co(t &Co) string {
	return t.str()
}

fn arr(t &[]int) string {
	return t.str()
}

fn mp(t &map[string]int) string {
	return t.str()
}

fn st(t &string) string {
	return t.str()
}

fn al(a &Nums) string {
	return a.str()
}

fn fx(a &[2]int) string {
	return a.str()
}

fn containers() {
	mut a := [1, 2]
	n := Nums([4])
	println(al(&n))
	f := [5, 6]!
	println(fx(&f))
	mut b := Box{
		a: [1]
		t: 'x'
	}
	println(b.a.str())
	p := &b
	println(p.a.str())
	println(p.t.str())
	for x in &[[1], [2]] {
		println(x.str())
	}
	for x in &[Ty(Num{1}), Ty('b')] {
		println(x.str())
	}
	mut aa := [[1], [2]]
	for mut x in aa {
		println(x.str())
	}
	q := unsafe { &[]int(nil) }
	println(q.str())
	r := &a
	println((*r).str())
	println(r.str().len)
	println([r].str())
	g := fn [r] () string {
		return r.str()
	}
	println(g())
	mut h := &a
	k := fn [mut h] () string {
		return h.str()
	}
	println(k())
}

fn main() {
	containers()
	a := Ty(Num{3})
	println(show(&a))
	p := &a
	println(p.str())
	mut m := Ty(Num{4})
	mut q := &m
	println(q.str())
	println(num(&Num{5}))
	r := &Num{6}
	println(r.str())
	println(cu(&Cu{7}))
	e := Co.b
	println(co(&e))
	println(arr(&[1, 2]))
	println(mp(&{
		'a': 1
	}))
	s := 'x'
	println(st(&s))
	sv := Sh(Num{8})
	println(sh(&sv))
	println('${p} ${r} ${&a}')
	println((&a).str())
	println((*p).str())
}
