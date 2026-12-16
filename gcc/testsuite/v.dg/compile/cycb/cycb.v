module cycb

import cyca

pub fn sum(p cyca.Pair) int {
	return p.a + p.b + cyca.base()
}
