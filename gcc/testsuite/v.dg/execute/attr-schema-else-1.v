// The `$else` of `$if attr !is Schema || ...` narrows the attribute to the
// schema, as V's documentation has narrowing follow negation and `||`.
@[attribute]
struct Sub {
	name string
}

@[attribute]
struct Other {}

struct Group {
	x    int    @[Other]
	leaf string @[Other; Sub: 'payload']
}

fn main() {
	$for field in Group.fields {
		$for attr in field.attributes {
			$if attr !is Sub || field.typ !is string {
			} $else {
				println('${field.name}: ${attr.name}')
			}
			$if !(attr is Other) {
				println('not other: ${attr.name}')
			}
		}
	}
}

// { dg-output-file "attr-schema-else-1.out" }
