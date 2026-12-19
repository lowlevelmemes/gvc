module gbox

pub struct Box[T] {
pub mut:
	value T
}

pub fn (b &Box[T]) get[T]() T {
	return b.value
}
