// As with the official compiler, where the branches of an if or a match
// give several values and some give `none` in a place, the values in that
// place are options of what the others give there, or what a call that
// returns several values gives there.
fn pair() (int, ?string) {
	return 1, 'ok'
}

fn ret(v int) (int, ?string) {
	return match v {
		0 { pair() }
		else { 2, 'x' }
	}
}

fn main() {
	for value in 0 .. 3 {
		c, d := match value {
			0 { 'value', 1 }
			else { none, 2 }
		}
		println('${c or { 'missing' }} ${d}')
		a, b, e := match value {
			0 { none, 1, 'first' }
			1 { 'middle', none, 'second' }
			else { 'last', 3, none }
		}
		println('${a or { 'missing' }} ${b or { 0 }} ${e or { 'missing' }}')
		f, g := if value == 0 {
			1, none
		} else if value == 1 {
			2, 'x'
		} else {
			3, 'y'
		}
		println('${f} ${g or { 'missing' }}')
		h, i := match value {
			0 { 2, none }
			else { pair() }
		}
		println('${h} ${i or { 'missing' }}')
		j, k := ret(value)
		println('${j} ${k or { 'missing' }}')
	}
}

// { dg-output-file "tuple-none-slots-1.out" }
