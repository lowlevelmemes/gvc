// `Sum(v)` of the variable of `$for v in Sum.variants` is the sum holding
// the default value of that variant, as with the official compiler.
module main

type Sum = int | string
type SumAlias = Sum

fn get_alias[T](val T, type_name string) T {
	$if T is $alias && T.unaliased_typ is $sumtype {
		$for v in val.variants {
			if type_name == typeof(v.typ).name {
				return T(v)
			}
		}
	}
	return T{}
}

fn main() {
	a_int := get_alias(SumAlias(Sum(10)), 'int')
	println(a_int)
	a_str := get_alias(SumAlias('foo'), 'string')
	println(a_str)
}

// { dg-do run }
// { dg-output-file "comptime-variant-cast-1.out" }
