// { dg-do compile }
// Arrays under an alias have no equals(), as with the official compiler.

type Nums = []int

fn main() {
	b := Nums([1, 2])
	println(b.equals([1, 2])) // { dg-error "no method" }
}
