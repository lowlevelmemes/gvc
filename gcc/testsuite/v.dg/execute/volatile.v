// volatile declares fields, globals and local variables whose accesses
// are volatile; for pointers, the accesses through them.
struct Regs {
mut:
	status u32
}

struct Dev {
	volatile regs &Regs
}

__global (
	volatile ticks = u64(3)
)

fn main() {
	mut r := Regs{
		status: 7
	}
	d := Dev{
		regs: &r
	}
	println(d.regs.status)
	mut volatile p := &r
	p.status = 9
	println(r.status)
	mut volatile n := 1
	n += 2
	println(n)
	ticks++
	println(ticks)
}

// { dg-do run }
// { dg-output-file "volatile.out" }
