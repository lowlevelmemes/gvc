// A dimension written `..` takes its length from an array literal only.
fn main() {
	row1 := [..]int[1, 2]
	row2 := [..]int[3, 4]
	g := [2][..]int[ // { dg-error "cannot infer the length of the fixed array" }
		row1,
		row2,
	]
	_ = g
}
