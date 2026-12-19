// `$for a in value.attributes` iterates the attributes of the enum value
// of an outer `$for value in E.values`, and `@['x']` is of the string
// kind, as V's documentation has them.
enum Colour {
	red   @[json: 'RED'; skip]
	green @['legacy']
	blue
}

fn main() {
	$for value in Colour.values {
		$for a in value.attributes {
			is_string := a.kind == .string
			println('${value.name}: ${a.name}|${a.has_arg}|${a.arg}|${is_string}')
		}
	}
}

// { dg-output-file "attr-enum-values-1.out" }
