module parts

import alias_1.gone

pub struct Part {
pub:
	box gone.Box
}

pub fn part(n int) Part {
	return Part{
		box: gone.make(n)
	}
}
