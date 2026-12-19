// `const C.NAME type` declares a constant of C, as vlib has it for those of
// headers: here an object of the C library.
const C.optind i32

pub const C.memory_order_relaxed i32
pub const C.memory_order_acquire i32
pub const C.memory_order_release i32

fn C.atomic_thread_fence(i32)
fn C.cpu_relax()

fn main() {
	println(C.optind)
	println(typeof(C.optind).name)
	C.atomic_thread_fence(C.memory_order_acquire)
	C.cpu_relax()
	C.atomic_thread_fence(C.memory_order_release)
	a, b, c := C.memory_order_relaxed, C.memory_order_acquire, C.memory_order_release
	println('${a} ${b} ${c}')
}

// { dg-output-file "c-const-decl-1.out" }
