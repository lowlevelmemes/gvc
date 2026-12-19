// @FILE after `#line N "file"` is the file as the directive names it, and
// @DIR that of the source file, as V's documentation has it.
fn main() {
	here := @DIR
	println(@FILE.all_after_last('/'))
	#line 7 "rel/name.v"
	println(@FILE)
	println(@LINE)
	println(@DIR == here)
	#line 3 "/abs/x.v"
	println(@FILE)
	println(@DIR == here)
}

// { dg-output-file "line-file-1.out" }
