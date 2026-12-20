// A naked function has no stack frame for V code to use.
// { dg-do compile { target x86_64-*-* } }

@[naked]
fn bad(x int) int { // { dg-error "a naked function can only have 'asm' blocks, as it has no stack frame" }
	return x
}

@[_naked]
fn good() {
	unsafe {
		asm volatile amd64 {
			ret
		}
	}
}

@[naked]
fn good_too() {
	$if amd64 {
		unsafe {
			asm volatile amd64 {
				ret
			}
		}
	}
}

@[naked]
fn empty() { // { dg-error "a naked function needs an 'asm' block, as it does not return by itself" }
	$if no_such_flag ? {
		unsafe {
			asm volatile amd64 {
				ret
			}
		}
	}
}

fn main() {
	good()
	good_too()
	empty()
	println(bad(4))
}
