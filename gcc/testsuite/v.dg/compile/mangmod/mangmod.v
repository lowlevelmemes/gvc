module mangmod

pub struct St {
pub:
	x int
}

pub struct Box[T] {
pub:
	v T
}

pub enum En {
	a
}

pub fn (e En) em() int {
	return int(e)
}

pub fn (a St) + (b St) St {
	return St{a.x + b.x}
}

pub fn (b Box[T]) bm() T {
	return b.v
}

pub fn (b Box[T]) gm[U](u U) U {
	return u
}

pub fn gen[T](x T) T {
	return x
}

pub fn plain() {}
