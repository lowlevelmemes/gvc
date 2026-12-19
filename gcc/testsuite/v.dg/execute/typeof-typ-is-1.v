// { dg-do run }
// `typeof[T]().typ` and `.unaliased_typ` in conditions on types, as with the
// official compiler.

type Number = int

fn typ[T](a T) int {
	$if typeof[T]().typ is $int {
		return 1
	} $else $if typeof[T]().typ is $string {
		return 2
	}
	return 0
}

fn unaliased[T](a T) int {
	$if typeof[T]().unaliased_typ is int {
		return 1
	}
	return 0
}

fn main() {
	println(typ(1))
	println(typ('a'))
	println(typ([1]))
	println(unaliased(Number(3)))
	println(unaliased('a'))
}

// { dg-output-file "typeof-typ-is-1.out" }
