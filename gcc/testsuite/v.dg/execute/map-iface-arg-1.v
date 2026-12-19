// { dg-do run }
// As with the official compiler, a map of interfaces is given and returned as
// one of an interface that they implement.

interface Named {
	name() string
}

interface Labeled {
	Named
	label() string
}

struct Item {
	n int
}

fn (i Item) name() string {
	return 'n${i.n}'
}

fn (i Item) label() string {
	return 'l${i.n}'
}

fn take(m map[string]Named) string {
	v := m['a'] or { return 'none' }
	return v.name()
}

fn two() (int, map[string]Labeled) {
	return 1, {
		'a': Labeled(Item{5})
	}
}

fn fwd() (int, map[string]Named) {
	return two()
}

fn main() {
	l := {
		'a': Labeled(Item{3})
	}
	_, m := fwd()
	println(take(m))
	println(take(l))
	println(ret(l)['a'] or { panic('none') }.name())
	mut n := l.clone()
	n['b'] = Item{7}
	println(all(n))
}

fn ret(m map[string]Labeled) map[string]Named {
	return m
}

fn all(m map[string]Named) string {
	mut s := ''
	for k, v in m {
		s += '${k}=${v.name()} '
	}
	return s
}

// { dg-output-file "map-iface-arg-1.out" }
