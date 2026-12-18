// As V's documentation has it, a free() method that frees its receiver
// itself, called on a named value, frees a shallow copy of it on the
// heap; a reference keeps its own storage.
struct Obs {
mut:
	seen int
}

struct Val {
	obs &Obs
mut:
	value int
}

@[unsafe]
fn (mut v Val) free() {
	v.obs.seen = v.value
	v.value = -1
	unsafe { free(voidptr(v)) }
}

fn main() {
	mut obs := Obs{}
	mut v := Val{
		obs:   &obs
		value: 42
	}
	unsafe { v.free() }
	println(obs.seen)
	println(v.value)
	mut r := &Val{
		obs:   &obs
		value: 7
	}
	unsafe { r.free() }
	println(obs.seen)
}

// { dg-do run }
// { dg-output "42(\r\n|\n|\r)42(\r\n|\n|\r)7" }
