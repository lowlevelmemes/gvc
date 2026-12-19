// The elements of a global array start out with the defaults of their fields,
// as those of other arrays do, which the official compiler leaves zero.
// { dg-do run }
// { dg-output-file "global-defaults-1.out" }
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
