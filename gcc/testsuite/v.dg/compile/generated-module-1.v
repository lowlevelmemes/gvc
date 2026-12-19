// The types of an @[generated] module do not start with a capital letter: the
// module's other files and those that import it tell them all the same, but
// for a literal without type arguments in a file that is not @[generated].
module main

import generated_1.gen

fn main() {
	v := gen._zbr_ty_Vec.make(3)
	println(v.scaled())
	println(gen._zbr_fn_origin().xPos)
	mode := gen._zbr_ty_Mode.fastMode
	println(mode == .fastMode)
	println(gen._zbr_fn_describe(gen._zbr_ty_Value(mode)))
	box := gen._zbr_box[string]{
		value: 'boxed'
	}
	println(box.value)
	value := gen._zbr_ty_Value(v)
	println(value is gen._zbr_ty_Vec)
	mut all := []gen._zbr_ty_Vec{}
	all << value as gen._zbr_ty_Vec
	println(all.len)
}

// { dg-do compile }
