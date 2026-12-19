@[generated]
module main

// A file that is @[generated] itself writes literals of the types of another
// such module too.
import generated_1.gen

struct _zbr_ty_Line {
	from gen._zbr_ty_Vec
}

fn main() {
	v := gen._zbr_ty_Vec{
		xPos: 3
	}
	l := _zbr_ty_Line{
		from: v
	}
	println(l.from.scaled())
}

// { dg-do compile }
