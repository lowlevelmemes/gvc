// { dg-do run }
// As V's documentation has it, a C global needs no declaration in V where the
// context gives its type.

fn main() {
	println(voidptr(C.stdin) != unsafe { nil })
	println(voidptr(C.stdout) != voidptr(C.stderr))
}

// { dg-output-file "c-symbol-context-1.out" }
