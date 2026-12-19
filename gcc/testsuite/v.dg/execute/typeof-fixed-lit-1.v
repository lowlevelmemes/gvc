// `[a]!` in typeof is a fixed array literal, also of a runtime value.
fn main() {
	v := `c`
	n := 3
	println(typeof([v]!).name)
	println(typeof(&[v]!).name)
	println(typeof([n, n]!).name)
	println(typeof([v]).name)
}

// { dg-output-file "typeof-fixed-lit-1.out" }
