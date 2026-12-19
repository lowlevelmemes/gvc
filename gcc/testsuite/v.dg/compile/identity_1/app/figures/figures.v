module figures

pub struct Thing {
pub mut:
	n int
}

pub fn (t Thing) twice() int {
	return t.n * 2
}
