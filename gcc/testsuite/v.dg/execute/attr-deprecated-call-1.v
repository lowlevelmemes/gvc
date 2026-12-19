// `@[deprecated(msg: m, after: d)]` is `@[deprecated: m]` and
// `@[deprecated_after: d]`, as with the official compiler.
@[deprecated(msg: 'use New instead', after: '2999-01-01')]
struct Old {}

@[deprecated('positional message')]
struct OldPositional {}

fn main() {
	$for attr in Old.attributes {
		println('${attr.name}: ${attr.arg}')
	}
	$for attr in OldPositional.attributes {
		println('${attr.name}: ${attr.arg}')
	}
}

// { dg-output-file "attr-deprecated-call-1.out" }
