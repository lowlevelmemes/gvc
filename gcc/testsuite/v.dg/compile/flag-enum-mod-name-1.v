// As with the official compiler, a flag enum of another module prints
// with the name of the type alone, as `Perm{.write}`.
module main

import enummod

fn main() {
	println(enummod.Perm.read | enummod.Perm.write)
}

// { dg-do compile }
// { dg-final { scan-assembler "\"Perm.\"" } }
// { dg-final { scan-assembler-not "enummod.Perm." } }
