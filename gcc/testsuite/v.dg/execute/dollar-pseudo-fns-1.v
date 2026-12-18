// { dg-output-file "dollar-pseudo-fns-1.out" }
// `$typeof`, `$sizeof`, `$isreftype`, `$__offsetof` and `$dump`.
struct S {
	a u8
	b int
}

fn main() {
	mut n := 1
	ptr := &n
	println($typeof(n).name)
	println($sizeof(n) == sizeof(n))
	println($sizeof[S]() == sizeof(S))
	println($isreftype(ptr))
	println($isreftype[int]())
	println($__offsetof(S, b) > $__offsetof(S, a))
	println($dump(n) == n)
}
