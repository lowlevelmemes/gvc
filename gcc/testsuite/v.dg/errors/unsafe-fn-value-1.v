// A function that @[unsafe] marks is a value only in unsafe code, from which
// any code could call it, and so is what a thread runs.
@[unsafe]
fn risky(n int) int {
	return n
}

struct Res {
	n int
}

@[unsafe]
fn (r Res) free() {
}

fn apply(f fn (int) int) int {
	return f(1)
}

fn main() {
	f := risky // { dg-error "'risky' is '@.unsafe.': it can be used as a value only in an 'unsafe' block" }
	println(apply(risky)) // { dg-error "'risky' is '@.unsafe.'" }
	println([1, 2].map(risky)) // { dg-error "'risky' is '@.unsafe.'" }
	g := unsafe { risky }
	println(apply(g))
	t := spawn risky(3) // { dg-error "function 'risky' must be called from an 'unsafe' block" }
	u := unsafe { spawn risky(4) }
	r := Res{}
	h := r.free // { dg-error "'free' is '@.unsafe.'" }
	println('${f(1)} ${t.wait()} ${u.wait()}')
	h()
}
