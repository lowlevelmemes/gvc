// A global without an initializer starts out with the defaults of the
// fields of its struct type, as T{} does.
struct Req {
	id       [2]u64 = [u64(7), 8]!
	revision u64    = 3
	name     string = 'req'
}

__global (
	plain Req
)

fn main() {
	println(plain.id[1])
	println(plain.revision)
	println(plain.name)
}

// { dg-do run }
// { dg-output-file "global-defaults.out" }
