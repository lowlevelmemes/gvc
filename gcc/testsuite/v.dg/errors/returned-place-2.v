// What has no address is not returned where a reference is expected.
// { dg-do compile }

struct Spec {
	arch string
}

fn make() Spec {
	return Spec{'made'}
}

fn call() &Spec {
	return make() // { dg-error "cannot use 'Spec' as '&Spec'" }
}

fn literal() ?&Spec {
	return Spec{'literal'} // { dg-error "cannot use 'Spec' as '&Spec'" }
}

fn map_value(m map[string]Spec) &Spec {
	return m['a'] // { dg-error "cannot use 'Spec' as '&Spec'" }
}

fn branch(c bool, a Spec, b Spec) &Spec {
	return if c { a } else { b } // { dg-error "cannot use 'Spec' as '&Spec'" }
}

fn main() {
	println(call().arch)
	println(literal() or { panic('none') }.arch)
	println(map_value({}).arch)
	println(branch(true, Spec{}, Spec{}).arch)
}
