// An enum may have both `none` and `@none`.
// { dg-do run }
// { dg-output-file "escaped-enum-1.out" }

enum Distinct {
	none = 2
	@none = 4
	@type = 7
	struct
}

enum First {
	@none = -10
	none  = 5
}

struct Holder {
	value First
}

fn score(d Distinct) int {
	return match d {
		.none { 1 }
		.@none { 2 }
		.type { 3 }
		.@struct { 4 }
	}
}

fn main() {
	a := [int(Distinct.@none)]u8{}
	b := [int(Distinct.none)]u8{}
	println('${a.len} ${b.len}')
	println(int(Distinct.@none))
	println(int(Distinct.none))
	println(int(Distinct.type))
	println(int(Distinct.@struct))
	mut v := Distinct.none
	println(v)
	v = .@none
	println(v)
	println(v == .@none)
	println(v == .none)
	println(score(.none))
	println(score(.@none))
	println(score(.@type))
	println(score(.struct))
	println(int(Holder{}.value))
	println(int(Holder{ value: .none }.value))
	println(int(Holder{ value: .@none }.value))
	println(Distinct.from('none') or { Distinct.struct })
	println(int(Distinct.from('none') or { Distinct.struct }))
	println(int(Distinct.from('@none') or { Distinct.struct }))
	println([Distinct.none, .@none, .type])
	$for e in Distinct.values {
		println('${e.name} ${int(e.value)}')
	}
}
