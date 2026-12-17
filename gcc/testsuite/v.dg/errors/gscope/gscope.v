@[has_globals]
module gscope

pub __global (
	gpub int
)

__global (
	gpriv int
)

pub fn bump() {
	gpub++
	gpriv++
}
