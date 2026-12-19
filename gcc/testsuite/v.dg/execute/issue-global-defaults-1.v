// With -fv-issue-compatible, the elements of a global array are zero.
// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-global-defaults-1.out" }
struct Pp {
	x int = 3
	s string = 'd'
}

struct Ww {
	p Pp
	n int
}

__global (
	one Pp
	arr [2]Pp
	deep [2][1]Ww
)

fn main() {
	println(one)
	println(arr)
	println(deep[1][0].p.x)
	here := [2]Pp{}
	println(here[1].x)
}
