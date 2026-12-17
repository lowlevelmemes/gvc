// Inline assembly: structured, raw, intel, memory operands and asm goto.
fn more() {
	mut value := 40
	increment := 2
	unsafe {
		asm amd64 intel {
			add value, increment
			; +r (value)
			; r (increment)
			; cc
		}
	}
	println(value)
	mut x := u64(5)
	unsafe {
		asm volatile amd64 {
			mov rax, x
			shl rax, 3
			mov x, rax
			; +r (x)
			;
			; rax
			  cc
		}
	}
	println(x)
	arr := [u32(7), 9, 11]!
	mut s := u32(0)
	p := unsafe { &arr[0] }
	unsafe {
		asm amd64 {
			mov eax, [p + 4]
			mov s, eax
			; =r (s)
			; r (p)
			; eax
		}
	}
	println(s)
	mut flag := 0
	unsafe {
		asm goto amd64 {
			jmp done
			; ; ; ; done
		}
	}
	flag = 1
done:
	println(flag)
}

fn structured() {
	a := 100
	b := 20
	mut c := 0
	unsafe {
		asm amd64 {
			mov rax, a
			add rax, b
			mov c, rax
			; =r (c) as c // output
			; r (a) as a // input
			  r (b) as b
			; rax // the docs example omits this clobber
		}
	}
	println('a: ${a}') // 100
	println('b: ${b}') // 20
	println('c: ${c}') // 120
}

fn raw() {
	mut value := i32(40)
	increment := i32(2)
	unsafe {
		asm amd64 raw {
			"addl %[increment], %[value]\n\t"
			; [value] "+r" (value)
			; [increment] "r" (increment)
			; cc
		}
	}
	assert value == 42
	println(value)
}

fn main() {
	structured()
	raw()
	more()
}

// { dg-do run { target x86_64-*-* } }
// { dg-output-file "asm-1.out" }
