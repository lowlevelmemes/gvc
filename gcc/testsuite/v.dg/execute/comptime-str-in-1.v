// `'x' in s` of strings known at compile time, in `$if`, tells whether s
// holds x, as with the official compiler.
struct Fields {
	prefix_first_name  string
	prefix_second_name string
}

fn main() {
	mut names := []string{}
	$for field in Fields.fields {
		name := field.name.trim_string_left('prefix_')
		$if 'first' in name {
			names << name.to_upper()
		} $else $if 'xyz' !in name {
			names << name
		}
	}
	println(names)
}

// { dg-output-file "comptime-str-in-1.out" }
