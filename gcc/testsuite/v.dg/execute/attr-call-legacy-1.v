// { dg-options "-Wno-attributes" }
// A loop over attributes has a call-style attribute that is no use of a
// schema as one of its first positional argument, if any, and one more
// for each of its named arguments, `name_key`, as with the official
// compiler.
@[one('a'); two(x: 'b'); three(7); four('c', y: 1); five(y: 1, 'd'); six(true); seven(); eight(.e)]
fn f() {}

fn main() {
	$for a in f.attributes {
		s := a.kind == .string
		n := a.kind == .number
		b := a.kind == .bool
		println('${a.name}|${a.has_arg}|${a.arg}|${s}|${n}|${b}')
	}
}

// { dg-output-file "attr-call-legacy-1.out" }
