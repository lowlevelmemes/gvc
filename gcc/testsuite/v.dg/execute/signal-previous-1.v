// The previous handler of a signal that was ignored does nothing when it is
// called, and ignores the signal when it is set again.
// { dg-do run }

import os

fn handler(_ os.Signal) {
}

fn C.raise(sig i32) i32

fn main() {
	ignore := unsafe { os.SignalHandler(voidptr(1)) } // SIG_IGN
	os.signal_opt(.usr1, ignore)!
	before := os.signal_opt(.usr1, handler)!
	before(.usr1)
	os.signal_opt(.usr1, before)!
	unsafe { C.raise(int(os.Signal.usr1)) }
	again := os.signal_opt(.usr1, handler)!
	again(.usr1)
}
