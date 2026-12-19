// What a condition with || and one that a variable holds narrow has its
// declared type where it is printed, captured, named by typeof or given by an
// array literal or a branch.
// { dg-do run }
// { dg-output-file "weak-narrow-1.out" }

struct P1 {
	n int
	f bool
}

struct Q1 {
	s string
}

type Ty = P1 | Q1

fn take(p P1) int {
	return p.n
}

fn whole(t Ty) string {
	return "w${t}"
}

fn exits(t Ty, skip bool) {
	if t !is P1 || skip {
		return
	}
	println(typeof(t).name)
	println(t)
	println('${t}')
	dump(t)
	println(t.str())
	println('${t.n} ${t.f}')
	println(take(t))
	println(whole(t))
	x := t
	println(typeof(x).name)
	println(x)
	println([t])
	println(t == t)
	println(t is P1)
	println(t == P1{4, true})
	b := if t.n == 4 { t } else { P1{} }
	println(b)
	println((t as P1).n)
	println(P1{
		...t
		n: 8
	})
	g := fn [t] () string {
		return typeof(t).name
	}
	println(g())
	match t {
		P1 { println('p') }
		Q1 { println('q') }
	}
}

fn stored_exit(t Ty) {
	other := t !is P1
	if other {
		return
	}
	println(typeof(t).name)
	println(t)
	println('${t}')
	dump(t)
	println(t.str())
	println('${t.n} ${t.f}')
	println(take(t))
	println(whole(t))
	x := t
	println(typeof(x).name)
	println(x)
	println([t])
	println(t == t)
	println(t is P1)
	println(t == P1{4, true})
	b := if t.n == 4 { t } else { P1{} }
	println(b)
	println((t as P1).n)
	println(P1{
		...t
		n: 8
	})
	g := fn [t] () string {
		return typeof(t).name
	}
	println(g())
	match t {
		P1 { println('p') }
		Q1 { println('q') }
	}
}

fn stored(t Ty) {
	ok := t is P1
	if ok {
		println(typeof(t).name)
		println(t)
		println('${t}')
		dump(t)
		println(t.str())
		println('${t.n} ${t.f}')
		println(take(t))
		println(whole(t))
		x := t
		println(typeof(x).name)
		println(x)
		println([t])
		println(t == t)
		println(t is P1)
		println(t == P1{4, true})
		b := if t.n == 4 { t } else { P1{} }
		println(b)
		println((t as P1).n)
		println(P1{
			...t
			n: 8
		})
		g := fn [t] () string {
			return typeof(t).name
		}
		println(g())
		match t {
			P1 { println('p') }
			Q1 { println('q') }
		}
	}
}

fn in_else(t Ty, skip bool) {
	if t !is P1 || skip {
		println('no')
	} else {
		println(typeof(t).name)
		println(t)
		println('${t}')
		dump(t)
		println(t.str())
		println('${t.n} ${t.f}')
		println(whole(t))
		x := t
		println(typeof(x).name)
		println(x)
		println([t])
		println(t == t)
		println(t is P1)
		println(t == P1{4, true})
		b := if t.n == 4 { t } else { P1{} }
		println(b)
		println((t as P1).n)
		println(P1{
			...t
			n: 8
		})
		g := fn [t] () string {
			return typeof(t).name
		}
		println(g())
		match t {
			P1 { println('p') }
			Q1 { println('q') }
		}
	}
}

fn types(t Ty, skip bool) {
	if t !is P1 || skip {
		return
	}
	println(typeof(t))
	println(typeof(t).idx == typeof[Ty]().idx)
}

fn main() {
	t := Ty(P1{4, true})
	exits(t, false)
	println('stored exit')
	stored_exit(t)
	println('stored')
	stored(t)
	println('else')
	in_else(t, false)
	println('types')
	types(t, false)
}
