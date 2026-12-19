// Without a v.mod, @VMODROOT is the directory of the source file.
// { dg-do run }
// { dg-output-file "vmod-root-1.out" }
fn main() {
	println(@VMODROOT == @DIR)
	println(@VMODROOT.len > 1)
}
