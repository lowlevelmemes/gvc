// As with the official compiler, a field that only one variant of a sum
// has is read from, and appended to, a sum that cannot be smart cast, as
// what a call gives or an element, which must hold that variant.
module main

struct RangeAuto {}

struct RangeEntries {
mut:
	entries []int
}

type Range = RangeAuto | RangeEntries

fn get(b bool) Range {
	return if b { Range(RangeEntries{[5, 6]}) } else { RangeAuto{} }
}

fn main() {
	println(get(true).entries)
	mut ranges := [Range(RangeAuto{}), RangeEntries{[3]}]
	ranges[1].entries << 4
	println(ranges[1].entries)
	println(get(false).entries)
}

// { dg-do run }
// { dg-output "\\\[5, 6\\\](\r\n|\n|\r)\\\[3, 4\\\](\r\n|\n|\r)V panic: as cast: cannot cast `main.RangeAuto` to `main.RangeEntries`" }
// { dg-shouldfail "panic" }
