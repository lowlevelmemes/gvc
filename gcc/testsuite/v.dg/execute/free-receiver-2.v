// A free() method that frees its receiver gets a copy of a named value, also
// where it keeps a reference to it, but the value itself of a @[heap] struct.
// { dg-do run }
// { dg-output-file "free-receiver-2.out" }

struct Seen {
mut:
	receiver voidptr
	value    int
}

struct Plain {
	seen &Seen
mut:
	value int
}

@[unsafe]
fn (mut p Plain) free() {
	p.seen.receiver = p
	p.seen.value = p.value
	p.value = -1
	unsafe { free(voidptr(p)) }
}

@[heap]
struct Heaped {
	seen  &Seen
	value int
}

@[unsafe]
fn (mut h Heaped) free() {
	h.seen.receiver = h
	h.seen.value = h.value
	unsafe { free(h) }
}

fn main() {
	mut seen := Seen{}
	mut p := Plain{
		seen:  &seen
		value: 42
	}
	unsafe { p.free() }
	println('${seen.value} ${p.value} ${seen.receiver == voidptr(&p)}')
	mut q := &Plain{
		seen:  &seen
		value: 73
	}
	at := voidptr(q)
	unsafe { q.free() }
	println('${seen.value} ${seen.receiver == at}')
	mut h := Heaped{
		seen:  &seen
		value: 83
	}
	ah := voidptr(&h)
	unsafe { h.free() }
	println('${seen.value} ${seen.receiver == ah}')
}
