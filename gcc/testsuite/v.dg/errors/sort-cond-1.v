// A sort condition compares `a` and `b` with `<` or `>`.
struct P {
	x int
}

fn neg(x int) int {
	return -x
}

fn main() {
	mut arr := [3, 1, 2]
	mut ps := [P{2}, P{1}]
	k := 1
	arr.sort(a == b) // { dg-error "can only use .<. or .>. comparison" }
	arr.sort(a < a) // { dg-error "cannot use same argument" }
	arr.sort(neg(a) < neg(b)) // { dg-error "can not access external variable .neg." }
	// { dg-error "can only use .a. or .b. as argument" "" { target *-*-* } .-1 }
	ps.sort(a.x < k) // { dg-error "can not access external variable .k." }
	arr.sort(-a < -b) // { dg-error "can only use .a. or .b. as argument" }
	// { dg-error "can only use ident, index, selector or call" "" { target *-*-* } .-1 }
	arr.sort(|x| x > 0) // { dg-error "lambda should have 2 parameters" }
	ps.sort() // { dg-error "custom sorting condition must be supplied for type .P." }
	// Accepted: fields, methods, parentheses, and any condition for sorted().
	ps.sort(a.x > b.x)
	arr.sort(a.str() < b.str())
	arr.sort((a) > (b))
	_ = arr.sorted(neg(a) < neg(b))
}
