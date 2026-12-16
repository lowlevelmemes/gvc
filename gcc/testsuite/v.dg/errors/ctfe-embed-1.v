// References cannot be embedded in the program.
fn get() &int {
	return &int(unsafe { nil })
}

const p = $comptime(get()) // { dg-error "cannot be embedded in the program" }

fn main() {}
