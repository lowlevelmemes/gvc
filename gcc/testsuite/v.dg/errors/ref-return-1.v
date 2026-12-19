// References that are not returned, and are not given among other values,
// where a value is expected.
// { dg-do compile }

struct Num {
	n int
}

type Ty = Num | string

fn opt(p &Num) ?Num {
	return p // { dg-error "cannot use '&Num' as '\\?Num'" }
}

fn variant(p &Num) Ty {
	return p // { dg-error "cannot use '&Num' as 'Ty'" }
}

fn paren() Num {
	mut c := &Num{4}
	return (c) // { dg-error "cannot use '&Num' as 'Num'" }
}

fn in_unsafe() Num {
	mut c := &Num{4}
	return unsafe { c } // { dg-error "cannot use '&Num' as 'Num'" }
}

fn branch(p &Num, c bool) Num {
	return if c { Num{1} } else { p } // { dg-error "cannot use '&Num' as 'Num'" }
}

fn main() {
	p := &Num{4}
	d := fn [p] () Num {
		return p // { dg-error "cannot use '&Num' as 'Num'" }
	}
	println(d())
	println([Num{1}, p]) // { dg-error "cannot use '&Num' as 'Num'" }
	m := {
		'x': Num{1}
		'y': p // { dg-error "cannot use '&Num' as 'Num'" }
	}
	println(m)
}
