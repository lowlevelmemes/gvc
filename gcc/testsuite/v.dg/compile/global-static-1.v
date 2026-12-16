// Globals with numeric, null and constant aggregate initializers are
// initialized statically, in their @[_linker_section] where they have
// one, not by the module's initialization function.
// { dg-options "-fdump-tree-gimple" }
module main

struct Resp {
	offset u64
}

struct Req {
	id       [2]u64 = [u64(0xc7b1dd30df4c8b88), 0x0a82e883a194f07b]!
	revision u64
	response &Resp
}

@[_linker_section: '.my_requests']
__global (
	req = Req{
		revision: 1
		response: unsafe { nil }
	}
)

__global (
	table = [u32(1), 2, 3]!
	count = u64(5)
)

fn main() {
	println(req.revision + u64(table[1]) + count)
}

// { dg-final { scan-assembler "\\.section\[ \t\]+\\.my_requests" } }
// { dg-final { scan-tree-dump-not "main__req = " "gimple" } }
// { dg-final { scan-tree-dump-not "main__table\\\[\[0-9\]+\\\] = " "gimple" } }
