// The name of a variable declared `mut` that holds a reference gives what it
// refers to where a value is returned.
// { dg-do run }
// { dg-output-file "mut-ref-return-1.out" }

struct Num {
mut:
	n int
}

struct Ptr {
	base &Ty
}

type Ty = Num | Ptr | string
type N2 = Num

fn strip(t &Ty) Ty {
	mut clean := t
	for clean is Ptr {
		clean = clean.base
	}
	return clean
}

fn plain() Num {
	mut c := &Num{4}
	c.n++
	return c
}

fn opt(c bool) ?Num {
	mut p := &Num{6}
	if c {
		return p
	}
	return none
}

fn res() !Num {
	mut p := &Num{7}
	return p
}

fn several() (Num, int) {
	p := &Num{8}
	return p, 1
}

fn param(mut c &Num) Num {
	c.n++
	return c
}

fn looped(mut ps []&Num) Num {
	for mut p in ps {
		p.n++
		return p
	}
	return Num{}
}

fn variant() Ty {
	mut p := &Num{9}
	return p
}

fn alias() N2 {
	mut p := &Num{10}
	return p
}

fn aliased() Num {
	mut p := &N2{
		n: 11
	}
	return p
}

fn deferred() Num {
	mut c := &Num{12}
	defer {
		c.n = 99
	}
	return c
}

fn main() {
	a := Ty(Num{3})
	b := Ty(Ptr{&a})
	println(strip(&Ty(Ptr{&b})))
	println(strip(&a))
	println(plain())
	println(opt(true)?)
	println(opt(false) == none)
	println(res()!)
	n, i := several()
	println('${n} ${i}')
	mut p := &Num{20}
	mut q := param(mut p)
	q.n = 50
	println('${p.n} ${q.n}')
	mut ps := [p]
	println(looped(mut ps))
	println(variant())
	println(alias())
	println(aliased())
	println(deferred())
	mut d := &Num{30}
	g := fn [mut d] () Num {
		return d
	}
	println(g())
}
