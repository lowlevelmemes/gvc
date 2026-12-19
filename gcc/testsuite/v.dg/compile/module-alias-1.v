// As V's documentation has it, a module whose alias.v has an `alias`
// attribute is the module that the attribute names, from its directory or
// from that of v.mod, and so are its submodules: both paths import the same
// types and functions, which keep the name of the module itself.  One whose
// target is no module is a module of its own.
module main

import alias_1.boxes
import alias_1.gone
import alias_1.moved as other
import alias_1.gone.parts
import alias_1.kept

fn take(b boxes.Box) int {
	return b.twice()
}

fn main() {
	a := gone.make(3)
	println(take(a))
	println(typeof(a).name)
	mut b := other.Box{
		n: 4
	}
	b = a
	println(b == boxes.make(3))
	println(gone.Kind.b)
	println(gone.answer)
	p := parts.part(5)
	println(take(p.box))
	println(kept.own())
}

// { dg-do compile }
// { dg-final { scan-assembler "boxes__make" } }
// { dg-final { scan-assembler "parts__part" } }
// { dg-final { scan-assembler-not "gone__" } }
// { dg-final { scan-assembler-not "other__" } }
