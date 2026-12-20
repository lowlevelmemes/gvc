// Accesses to volatile objects, and through volatile pointers, are not
// optimized away.
// { dg-options "-O2 -fdump-tree-optimized" }
struct Regs {
	status u32
}

struct Dev {
	volatile regs &Regs
}

__global (
	volatile flag = u32(0)
)

fn wait_regs(d &Dev) {
	for d.regs.status == 0 {
	}
}

fn wait_flag() {
	for flag == 0 {
	}
}

fn wait_local(p &Regs) {
	mut volatile r := unsafe { p }
	for r.status == 0 {
	}
}

fn main() {
	mut r := Regs{
		status: 1
	}
	wait_regs(&Dev{
		regs: &r
	})
	flag = 1
	wait_flag()
	wait_local(&r)
}

// { dg-final { scan-tree-dump "=\{v\} \[^\n\]*->status;" "optimized" } }
// { dg-final { scan-tree-dump "=\{v\} main__flag;" "optimized" } }
