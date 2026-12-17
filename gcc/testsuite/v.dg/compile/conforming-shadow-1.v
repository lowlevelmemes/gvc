// With -fv-strictly-conforming, an anonymous function may redeclare what
// it captures, and select may receive into a new variable of the name of
// one around it, as with the official V compiler.
// { dg-options "-fv-strictly-conforming" }
fn main() {
	x := 1
	f := fn [x] () int {
		x := 2
		return x
	}
	ch := chan int{cap: 1}
	ch <- 5
	select {
		x := <-ch {
			println(x)
		}
	}
	println(f() + x)
}
