// As with the official compiler, `?&T(o)` of an option O of T is an option
// of a reference to what O holds, or none.
@[noinline]
fn active_pointer(present bool) ?&string {
	value := if present { ?string('present') } else { ?string(none) }
	return ?&string(value)
}

fn main() {
	pointer := active_pointer(true) or { panic('none') }
	println(*pointer)
	println(active_pointer(false) == none)
}

// { dg-output-file "opt-ref-cast-1.out" }
