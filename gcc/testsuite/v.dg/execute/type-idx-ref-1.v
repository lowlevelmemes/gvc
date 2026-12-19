// The number of a reference type is that of its type and 65536 for each `&`.
// { dg-do run }
// { dg-output-file "type-idx-ref-1.out" }

struct User {}

type Al = User
type Su = User | int

fn main() {
	u := typeof[User]().idx
	println(typeof[&User]().idx - u)
	println(typeof[&&User]().idx - u)
	println(u & 0xff0000)
	println(typeof[[]User]().idx & 0xff0000)
	println(typeof[&[]User]().idx - typeof[[]User]().idx)
	println(typeof[&Al]().idx - typeof[Al]().idx)
	println(typeof[&Su]().idx - typeof[Su]().idx)
	println(typeof[&map[string]int]().idx - typeof[map[string]int]().idx)
	println(typeof[?&User]().idx - u)
	x := &User{}
	println(typeof(x).idx - u)
}
