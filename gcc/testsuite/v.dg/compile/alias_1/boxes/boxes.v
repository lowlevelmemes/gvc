module boxes

pub struct Box {
pub mut:
	n int
}

pub enum Kind {
	a
	b
}

pub const answer = 42

pub fn make(n int) Box {
	return Box{n}
}

pub fn (b Box) twice() int {
	return b.n * 2
}
