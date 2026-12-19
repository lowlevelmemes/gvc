// As V's documentation has it, a call of a C function that neither the
// module nor what it imports declares uses the declaration of the builtin
// module, where that has one.
struct Guard {
mut:
	m [8]u64
}

fn main() {
	mut g := Guard{}
	println(C.pthread_mutex_init(&g.m[0], unsafe { nil }))
	println(C.pthread_mutex_lock(&g.m[0]))
	println(C.pthread_mutex_unlock(&g.m[0]))
	println(C.pthread_mutex_destroy(&g.m[0]))
	println(C.getpid() > 0)
	println(typeof(C.getpid()).name)
	println(C.isatty(99))
	f := C.fopen(c'/dev/null', c'r')
	println(isnil(f))
	println(C.feof(f))
	at := C.ftell(f)
	println(at)
	println(typeof(at).name)
	println(C.fclose(f))
	println(C.strcasecmp(c'Hello', c'hELLO'))
	println(C.floor(2.5) + C.ceil(2.5))
	println(sizeof(C.ptrdiff_t))
	n := C.ptrdiff_t(5)
	println(int(n) + 1)
	C.fputs(c'written by C\n', C.stdout)
	C.fprintf(C.stdout, c'%s %d\n', c'formatted', 7)
	C.fflush(C.stdout)
}

// { dg-output-file "c-builtin-decls-1.out" }
