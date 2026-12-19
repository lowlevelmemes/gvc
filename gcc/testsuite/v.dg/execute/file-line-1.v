// @FILE_LINE has the name of the file alone, as with the official compiler.
// { dg-do run }
// { dg-output-file "file-line-1.out" }

fn main() {
	println(@FILE_LINE)
	#line 42 "src/app.zbr"
	println(@FILE_LINE)
}
