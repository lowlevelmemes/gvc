// Inline assembly does what it will with memory: it is only allowed in
// unsafe code.
// { dg-do compile { target x86_64-*-* } }
module main

@[unsafe]
fn raw() u64 {
	mut x := u64(0)
	asm amd64 {
		mov x, 2
		; =r (x)
	}
	return x
}

fn main() {
	mut x := u64(0)
	asm amd64 { // { dg-error "'asm' blocks are only allowed in 'unsafe' code" }
		mov x, 1
		; =r (x)
	}
	unsafe {
		asm amd64 {
			mov x, 3
			; =r (x)
		}
	}
	println(x + unsafe { raw() })
}
