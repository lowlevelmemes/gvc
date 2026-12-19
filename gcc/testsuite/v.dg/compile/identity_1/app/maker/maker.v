module maker

import figures

pub fn make(n int) figures.Thing {
	return figures.Thing{
		n: n
	}
}
