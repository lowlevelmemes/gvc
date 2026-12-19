// A program that uses the module v.reflection fills its tables when it
// starts, as the official compiler has it.
// { dg-do compile }
// { dg-final { scan-assembler "reflection__add_module" } }
// { dg-final { scan-assembler "reflection__add_type_symbol" } }
// { dg-final { scan-assembler "reflection__add_func" } }
// { dg-final { scan-assembler "Tabulated" } }
// { dg-final { scan-assembler "an_attribute" } }
module main

import v.reflection

@['an_attribute']
struct Tabulated {
	field map[string][]int
}

enum Colour {
	red
	@type
}

type Either = Tabulated | int

interface Shape {
	area(scale f64) f64
}

fn (t Tabulated) method(mut x []int) !int {
	return x.len
}

fn several(a ...string) (int, string) {
	return a.len, ''
}

fn main() {
	println(reflection.get_modules().len)
}
