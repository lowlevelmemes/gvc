module bvinitok

pub __global (
	counter = u64(5)
)

pub struct Lock {
mut:
	held bool
}

@[before_vinit]
pub fn Lock.new() Lock {
	return Lock{}
}

@[before_vinit]
pub fn (mut l Lock) acquire() {
	l.held = true
}

pub fn (mut l Lock) release() {
	l.held = false
}

@[before_vinit]
pub fn ident[T](x T) T {
	return x
}
