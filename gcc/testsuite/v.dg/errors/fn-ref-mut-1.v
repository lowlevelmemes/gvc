// { dg-do compile }
// A function or a method that may change what it takes by reference is none
// that is given references only to read, outside unsafe code.

struct Pair {
mut:
	n int
}

interface Reader {
	take(p &Pair)
}

interface Changer {
	take(mut p Pair)
}

struct Reads {}

fn (r Reads) take(p &Pair) {
	println(p.n)
}

struct Changes {}

fn (c Changes) take(mut p Pair) {
	p.n = 5
}

type Fr = fn (&Pair)
type Fm = fn (mut Pair)

const c = Pair{1}

fn read(p &Pair) {
	println(p.n)
}

fn change(mut p Pair) {
	p.n = 5
}

fn run(f fn (&Pair)) {
	f(&c)
}

fn run_mut(f fn (mut Pair)) {
	mut p := Pair{1}
	f(mut p)
}

fn run_reader(r Reader) {
	r.take(&c)
}

fn run_changer(r Changer) {
	mut p := Pair{1}
	r.take(mut p)
}

struct Holder {
	f fn (&Pair)    @[required]
	g fn (mut Pair) @[required]
}

fn main() {
	run(read)
	run(change) // { dg-error "'fn .mut Pair.' may change what 'fn .Pair.' is given only to read, which is only allowed in 'unsafe' code" }
	run(unsafe { change })
	run_mut(read)
	run_mut(change)
	run_reader(Reads{})
	run_reader(Changes{}) // { dg-error "'Changes' does not implement interface 'Reader': method `take` has different parameter types" }
	run_changer(Reads{})
	run_changer(Changes{})
	_ := Fr(change) // { dg-error "casting a function value from one function signature, to another function signature, should be done inside 'unsafe..' blocks" }
	_ := Fm(read)
	mut o := ?Fr(none)
	o = change // { dg-error "may change what" }
	println(o == none)
	_ := Holder{
		f: change // { dg-error "cannot use 'fn .mut Pair.' as 'fn .Pair.' in field value" }
		g: read // { dg-error "cannot use 'fn .Pair.' as 'fn .mut Pair.' in field value" }
	}
}
