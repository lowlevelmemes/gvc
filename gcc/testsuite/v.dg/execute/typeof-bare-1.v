// As with the official compiler, the bare typeof of a sum read from a
// place names the variant it holds, that of an interface its own type, and
// that of a literal `int literal`.
struct Abc {}

struct Xyz {}

type MySum = Abc | Xyz

interface Ii {}

fn bare(x MySum) string {
	return unsafe { typeof(x) }
}

fn named(x MySum) string {
	return typeof(x).name
}

fn ibare(x Ii) string {
	return unsafe { typeof(x) }
}

fn main() {
	println(bare(Abc{}))
	println(bare(Xyz{}))
	println(named(Xyz{}))
	println(ibare(Abc{}))
	println(unsafe { typeof(42) })
}

// { dg-do run }
// { dg-output "Abc(\r\n|\n|\r)Xyz(\r\n|\n|\r)MySum(\r\n|\n|\r)Ii(\r\n|\n|\r)int literal" }
