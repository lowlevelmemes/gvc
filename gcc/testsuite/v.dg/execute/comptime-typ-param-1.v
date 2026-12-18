// { dg-output-file "comptime-typ-param-1.out" }
// `T.typ` of a type parameter is the type argument.
fn write[T](out T) string {
	$if T.typ is bool {
		return 'FOO'
	} $else $if T.typ !is bool {
		return 'BAR'
	}
	return 'EMPTY'
}

fn kind[T]() string {
	$if T.typ is $int {
		return 'int'
	} $else $if T.typ is $string {
		return 'string'
	}
	return 'other'
}

fn main() {
	println(write[bool](false))
	println(write[int](1))
	println(kind[i64]())
	println(kind[f64]())
	println(kind[string]())
}
