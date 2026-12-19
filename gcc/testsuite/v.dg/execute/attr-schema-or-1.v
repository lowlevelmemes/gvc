// Where `a || b` holds at compile time, the side that held narrows an
// attribute to a schema, b where a does not, but nothing narrows where
// `a && b` does not hold; and the right side of either is tested under
// the narrowing that the left one gives.

@[attribute]
struct Collision {
	name    string
	arg     string
	has_arg bool
	kind    int
}

@[Collision('custom', arg: 'value', has_arg: false, kind: 7); 'legacy']
struct Decl {}

fn main() {
	mut seen := []string{}
	$for attr in Decl.attributes {
		$if attr is Collision || attr.name == 'unused' {
			$if attr.name == 'custom' && attr.arg == 'value' && !attr.has_arg && attr.kind == 7 {
				seen << 'positive-or'
			} $else {
				seen << 'positive-or-not-narrowed'
			}
		}
		$if attr is Collision && attr.name == 'custom' {
			seen << 'positive-and'
		}
		$if attr !is Collision || attr.name == 'unused' {
			seen << 'legacy-or ${attr.name}'
		} $else {
			$if attr.name == 'custom' {
				seen << 'negative-or-else'
			} $else {
				seen << 'negative-or-else-not-narrowed'
			}
		}
		$if attr !is Collision && attr.name == 'unused' {
			seen << 'never'
		} $else {
			$if attr.name == 'custom' {
				seen << 'negative-and-else'
			} $else {
				seen << 'negative-and-else ${attr.name}'
			}
		}
		$if attr.name == 'unused' || attr is Collision {
			$if attr.name == 'custom' {
				seen << 'right-or'
			}
		}
	}
	println(seen)
}

// { dg-output-file "attr-schema-or-1.out" }
