// { dg-output-file "comptime-field-variants-1.out" }
// `$for v in field.typ.variants` of the field of an outer `$for`.
type Mixed = []bool | []int | string

struct Holder {
	n int
	t Mixed
}

fn variant_names[T]() []string {
	mut names := []string{}
	$for field in T.fields {
		$if field.typ is $sumtype {
			$for variant in field.typ.variants {
				names << typeof(variant.typ).name
			}
		}
	}
	return names
}

fn main() {
	println(variant_names[Holder]())
}
