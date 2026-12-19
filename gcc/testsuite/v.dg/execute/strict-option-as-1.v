// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// `x? as T` of an option that is none is a zero value.
fn none_int() ?int {
	return none
}

fn main() {
	mut a := ?int(none)
	println(a? as int)
	a = 5
	println(a? as int)
	s := ?string(none)
	println('[${s? as string}]')
	println(none_int()? as int)
}

// { dg-output-file "strict-option-as-1.out" }
