// As V's documentation has it, the formatting of an interface value skips
// an @[unsafe] str() of what it holds, or of the interface, which then
// prints as an empty value of its type, as with the official compiler,
// which calls it, without saying anything, for the value itself.
// { dg-options "-fv-strictly-conforming" }
module main

interface Dd {}

interface Ud {
	@[unsafe]
	str() string
}

struct Rr {
	value int
}

@[unsafe]
fn (r Rr) str() string {
	return 'unsafe str'
}

struct Holder {
	d Dd
}

fn main() {
	r := Rr{7}
	println(r)
	println(Dd(r))
	println(Ud(Rr{8}))
	println(Holder{Dd(r)})
	println(unsafe { Ud(r).str() })
}

// { dg-do run }
// { dg-output-file "iface-unsafe-str-1.out" }
