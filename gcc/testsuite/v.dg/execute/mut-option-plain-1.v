// { dg-do run }
// A `mut a ?T` parameter is an option that refers to the value of the caller:
// what changes through it reaches the caller, while a new value for the option
// is only that of an option of the caller, after the call.
struct Foo {
mut:
	n int
}

struct Keep {
mut:
	r &Foo = unsafe { nil }
}

interface Named {
	name() string
mut:
	rename(s string)
}

struct Cat {
mut:
	n string
}

fn (c Cat) name() string {
	return c.n
}

fn (mut c Cat) rename(s string) {
	c.n = s
}

fn keep(mut a ?Foo, mut k Keep) {
	if mut v := a {
		k.r = unsafe { &v }
		v.n++
	}
}

fn order(mut a ?[]int) {
	if mut v := a {
		a = [9]
		v << 1
	}
}

fn both(mut a ?Foo) {
	if mut v := a {
		v.n = 50
	}
	a = none
}

fn after(mut a ?[]int) int {
	a = [7, 8]
	if mut v := a {
		v << 9
		return v.len
	}
	return -1
}

fn bump_ref(mut a ?&Foo) {
	if mut v := a {
		v.n += 100
	}
}

fn rename(mut a ?Named) {
	if mut v := a {
		v.rename('tom')
	}
}

fn each(mut a ?[]int) {
	for mut x in a {
		x *= 2
	}
}

fn pass(mut a ?[]int) {
	each(mut a)
}

fn run(mut k Keep) {
	mut f := Foo{ n: 1 }
	keep(mut f, mut k)
	f.n += 10
	println(k.r.n)
}

fn main() {
	mut k := Keep{}
	run(mut k)
	println(k.r.n)
	mut x := ?[]int([1, 2])
	order(mut x)
	println(x)
	mut y := [1, 2]
	order(mut y)
	println(y)
	mut z := Foo{ n: 3 }
	both(mut z)
	println(z)
	bump_ref(mut z)
	println(z)
	mut w := ?Foo(Foo{ n: 3 })
	both(mut w)
	println(w)
	println('${after(mut y)} ${y}')
	println('${after(mut x)} ${x}')
	mut c := Cat{'kitty'}
	mut d := Named(c)
	rename(mut d)
	println('${c.n} ${d.name()}')
	mut e := ?[]int(none)
	order(mut e)
	println(e)
	println('${after(mut e)} ${e}')
	pass(mut y)
	println(y)
	pass(mut x)
	println(x)
}

// { dg-output-file "mut-option-plain-1.out" }
