// As with the official compiler, a method may take an interface that
// implements the one that the interface method takes, which the method
// tables convert arguments to, also those made at run time.
interface Eq {
	eq(other Eq) bool
}

interface Ord {
	Eq
	lt(other Ord) bool
}

interface Shower {
	show() string
}

struct Int {
	value int
}

fn (i Int) eq(other Ord) bool {
	if other is Int {
		return i.value == other.value
	}
	return false
}

fn (i Int) lt(other Ord) bool {
	if other is Int {
		return i.value < other.value
	}
	return false
}

fn (i Int) show() string {
	return 'Int(${i.value})'
}

fn compare(x Ord, y Ord) {
	println(x.eq(y))
	println(x.lt(y))
	println(y.lt(x))
}

fn main() {
	compare(Int{1}, Int{2})
	e := Eq(Int{3})
	println(e.eq(e))
	// A method table made at run time converts the arguments too.
	s := Shower(Int{4})
	if s is Ord {
		println(s.eq(Int{4}))
		println(s.lt(Int{5}))
	}
	o := s as Ord
	println(o.lt(Int{3}))
}

// { dg-do run }
// { dg-output-file "iface-embed-param-1.out" }
