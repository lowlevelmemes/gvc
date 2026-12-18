// { dg-output-file "comptime-in-list-1.out" }
// `in` and `!in` with lists of types and of values in `$if`.
type Sum = f64 | int

struct Fields {
	a int
	b ?int
	c []string
	d map[string]int
}

fn check[T](val T) string {
	$if T in [$array, $struct] {
		return 'array or struct'
	} $else $if T in [u8, u16, u32] {
		return 'unsigned'
	} $else $if T in [i64, $int] {
		return 'int'
	} $else $if T in [$map, map] {
		return 'map'
	} $else $if T in [Sum, $float] {
		return 'Sum or float'
	}
	return ''
}

fn main() {
	println(check(1))
	println(check(u16(1)))
	println(check([1]))
	println(check({
		'a': 1
	}))
	println(check(Sum(1)))
	println(check(1.5))
	println(check('s'))
	mut s := ''
	$for f in Fields.fields {
		$if f.typ in [?int, string] {
			s += '${f.name}:opt,'
		}
		$if f.typ !in [int, ?int] {
			s += '${f.name}:not,'
		}
		$if f.name in ['a', 'd'] {
			s += '${f.name}:named,'
		}
	}
	println(s)
}
