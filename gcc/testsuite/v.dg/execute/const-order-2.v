// Also those that a function literal of the called function reads, which the
// official compiler leaves uninitialized then.
// { dg-do run }
// { dg-output-file "const-order-2.out" }

const in_closure = apply()
const direct = fn () int {
	return factor * 2
}()
const factor = [2, 3].len * 5

fn apply() int {
	f := fn () int {
		return factor + 1
	}
	return f()
}

fn main() {
	println(in_closure)
	println(direct)
}
