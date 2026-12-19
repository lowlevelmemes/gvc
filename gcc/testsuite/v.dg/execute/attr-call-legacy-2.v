// A use of a schema is one attribute in a loop over attributes, of its
// first positional argument, and in the run-time view of a field's
// attributes as the other call-style attributes are.
@[attribute]
struct Route {
	path  string
	count int
}

struct S {
	f int @[Route('field', count: 3); json: 'f']
	g int @[Route(path: 'named', count: 4)]
}

fn main() {
	$for field in S.fields {
		$for a in field.attributes {
			$if a is Route {
				println('${field.name} ct: ${a.path} ${a.count}')
			} $else {
				println('${field.name} ct other: ${a.name}|${a.has_arg}|${a.arg}')
			}
		}
		for a in field.attributes {
			println('${field.name} rt: ${a.name}|${a.has_arg}|${a.arg}')
		}
	}
}

// { dg-output-file "attr-call-legacy-2.out" }
