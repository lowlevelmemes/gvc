// { dg-do compile }
// What a method of an interface takes and may change is what the methods that
// implement it take and may change: a `mut` or a shared argument refers to a
// value, which another one is.

interface Filler {
	fill(a []int)
}

interface MutFiller {
	fill(mut a []int)
}

interface Doer {
	do() int
}

interface MutDoer {
mut:
	do() int
}

interface Named {
mut:
	name string
}

struct Sa {
	name string
mut:
	n int
}

fn (s Sa) fill(mut a []int) {
	a << 5
}

struct Sb {
mut:
	name string
}

fn (s Sb) fill(a []int) {
	println(a)
}

fn (mut s Sb) do() int {
	s.name = 'changed'
	return 1
}

struct Sc {
	Sb
}

struct Sd {
mut:
	n int
}

fn (shared s Sd) do() int {
	lock s {
		s.n++
		return s.n
	}
}

fn (s Sd) fill(shared a []int) {
	lock a {
		a << 5
	}
}

struct Se[T] {
mut:
	v T
}

fn (mut s Se[T]) do() int {
	s.v = T(5)
	return 1
}

const c = Sb{'const'}

fn fill(f Filler) {
	f.fill([1, 2])
}

fn fill_mut(f MutFiller) {
	mut a := [1, 2]
	f.fill(mut a)
}

fn do(d Doer) {
	println(d.do())
}

fn do_mut(mut d MutDoer) {
	println(d.do())
}

fn name(n Named) {
	println(n.name)
}

fn main() {
	fill(Sa{}) // { dg-error "'Sa' does not implement interface 'Filler': method `fill` has different parameter types" }
	fill(Sb{})
	fill(Sd{}) // { dg-error "'Sd' does not implement interface 'Filler': method `fill` takes a `shared` value" }
	fill_mut(Sa{})
	fill_mut(Sb{}) // { dg-error "'Sb' does not implement interface 'MutFiller': method `fill` has different parameter types" }
	do(c) // { dg-error "'Sb' does not implement interface 'Doer': method `do` has a `mut` receiver, but that of the interface is not in its `mut:` section" }
	do(&c) // { dg-error "'Sb' does not implement interface 'Doer': method `do` has a `mut` receiver" }
	do(Sc{}) // { dg-error "'Sc' does not implement interface 'Doer': method `do` has a `mut` receiver" }
	do(Sd{}) // { dg-error "'Sd' does not implement interface 'Doer': method `do` takes a `shared` value" }
	do(Se[int]{5}) // { dg-error "does not implement interface 'Doer': method `do` has a `mut` receiver" }
	mut d := Sd{}
	do_mut(mut d) // { dg-error "'Sd' does not implement interface 'MutDoer': method `do` takes a `shared` value" }
	mut b := Sb{}
	do_mut(mut b)
	name(Sa{}) // { dg-error "'Sa' does not implement interface 'Named': field `name` must be mutable" }
	name(b)
}
