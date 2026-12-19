// As with the official compiler, the builtin static methods of an enum,
// from(), zero() and from_string(), are called through its module too.
module main

import enummod

fn main() {
	println(enummod.Color.from_string('green') or { enummod.Color.red })
	println(enummod.Color.from(0) or { enummod.Color.green })
	println(enummod.Perm.zero())
	println(enummod.Perm.zero() | enummod.Perm.write)
}

// { dg-do compile }
