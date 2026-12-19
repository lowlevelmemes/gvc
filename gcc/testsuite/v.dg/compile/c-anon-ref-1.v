// The references in an anonymous struct of a C struct are C's, which starts
// them out null.
// { dg-do compile }

struct C.device {
	id i32
}

struct C.config {
mut:
	playback struct {
		device   &C.device
		channels i32
	}
}

fn C.open_device(cfg &C.config) i32

fn main() {
	mut cfg := C.config{}
	cfg.playback.channels = 2
	println(C.open_device(&cfg))
}
