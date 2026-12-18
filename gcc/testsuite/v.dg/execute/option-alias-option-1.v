// { dg-do run }
// { dg-output-file "option-alias-option-1.out" }

type AorB = u8 | u16

type MaybeAorB = ?AorB

type PayloadAlias = int

type MaybePayloadAlias = ?PayloadAlias

fn (value PayloadAlias) str() string {
	return 'PayloadAlias(${int(value)})'
}

fn main() {
	// An option of an alias of an option is that option.
	a := ?MaybeAorB(u8(1))
	println('${a}')
	b := ?MaybePayloadAlias(PayloadAlias(1))
	println('${b}')
	e := ?MaybeAorB(none)
	println(e == none)
}
