// `T.typ` names no type but a type parameter.
fn main() {
	$if int.typ is int { // { dg-error "undefined ident: .int." }
		println('a')
	}
}
