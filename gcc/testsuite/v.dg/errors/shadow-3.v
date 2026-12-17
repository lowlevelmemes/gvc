// V's documentation lets the locals of an anonymous function have the
// names of the variables around it that it does not capture, and no
// shadowing otherwise: gvc refuses to redeclare a capture, or the variable
// that select receives into, which the official compiler accepts.
fn main() {
	x := 1
	f := fn [x] () int {
		x := 2 // { dg-error "redefinition of 'x', which the anonymous function captures" }
		return x
	}
	g := fn [x] () {
		for x in 0 .. 2 { // { dg-error "redefinition of 'x', which the anonymous function captures" }
			println(x)
		}
	}
	g()
	ch := chan int{cap: 1}
	ch <- 5
	select {
		x := <-ch { // { dg-error "redefinition of 'x'" }
			println(x)
		}
	}
	println(f() + x)
}
