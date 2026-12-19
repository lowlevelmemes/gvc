// As with the official compiler, where nothing else gives the types of
// the values of the branches of an if or a match, an option or a result
// that a call gives among them is not made of a payload that another
// branch gives there, and `none` is only for an option.
fn pair() (int, ?string) {
	return 1, 'ok'
}

fn rpair() (int, !string) {
	return 1, 'ok'
}

fn main() {
	n := 1
	a, b := match n {
		0 { pair() }
		else { 2, 'x' } // { dg-error "cannot use 'string' as '.string' in branch value" }
	}
	c, d := match n {
		0 { rpair() }
		else { 2, 'y' } // { dg-error "cannot use 'string' as '!string' in branch value" }
	}
	e, f := if n == 0 { 1, 'z' } else { pair() } // { dg-error "cannot use" }
	_ = a
	_ = b
	_ = c
	_ = d
	_ = e
	_ = f
}
