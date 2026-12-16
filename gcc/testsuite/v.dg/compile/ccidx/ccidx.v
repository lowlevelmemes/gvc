module ccidx

pub const vintr = 2
pub const nccs = 8

pub struct Termios {
pub mut:
	c_cc [nccs]u8
}
