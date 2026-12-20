// Evaluation at compile time is limited in time and memory, from the constants
// it needs on, and neither runs assembly nor starts threads.
// { dg-do compile { target x86_64-*-* } }
// { dg-options "-fv-ctfe-time-limit=1" }
// { dg-require-effective-target lp64 }
// { dg-prune-output "V panic: out of memory" }

fn big() int {
	bytes := []u8{len: 5 << 30}
	return bytes.len
}

fn assembly() int {
	mut r := u64(0)
	unsafe {
		asm amd64 {
			mov r, 5
			; =r (r)
		}
	}
	return int(r)
}

fn five() int {
	return 5
}

fn thread_() int {
	t := spawn five()
	return t.wait()
}

const a = $comptime(big()) // { dg-error "compile-time evaluation failed" }
const b = $comptime(assembly()) // { dg-error "compile-time evaluation cannot run assembly" }
const c = $comptime(thread_()) // { dg-error "compile-time evaluation cannot start threads" }

fn main() {
	println('${a} ${b} ${c}')
}
