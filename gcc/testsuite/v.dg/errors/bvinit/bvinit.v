module bvinit

pub __global (
	plain = 3
	setup = 1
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

fn init() {
	setup = 2
}
