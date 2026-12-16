module cyca

import cycb

pub struct Pair {
pub:
	a int
	b int
}

pub fn twice(p Pair) int {
	return cycb.sum(p) * 2
}

pub fn base() int {
	return 0
}
