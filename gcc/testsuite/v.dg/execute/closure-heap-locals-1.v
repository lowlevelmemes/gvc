// The locals of function literals whose address escapes live on the
// heap, as those of functions do.
struct S {
	x int
	y int
}

@[noinline]
fn clobber() int {
	mut a := [64]int{}
	for i in 0 .. 64 {
		a[i] = i * 1000
	}
	return a[63]
}

fn main() {
	f := fn (v int) &S {
		s := S{
			x: v
			y: v + 1
		}
		return &s
	}
	g := fn (v int) &int {
		s := S{
			x: v
			y: v + 1
		}
		return &s.y
	}
	h := fn (v int) &int {
		s := S{
			x: v
			y: v + 1
		}
		p := &s.y
		return p
	}
	a := f(1)
	b := g(10)
	c := h(100)
	clobber()
	println('${a.y} ${*b} ${*c}')
}

// { dg-output-file "closure-heap-locals-1.out" }
