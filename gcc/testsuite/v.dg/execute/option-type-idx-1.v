// An option has the type index of what it wraps, as with the official
// compiler, also as a variant of a sum.
type Value = ?int | string

fn idx_of[T](x T) int {
	return typeof[T]().idx
}

fn main() {
	println(idx_of(?int(42)) == idx_of(42))
	v := Value(?int(42))
	println(v.type_idx() == idx_of(42))
	println(v is ?int)
	w := Value(?int(none))
	println(w.type_idx() == idx_of(42))
}

// { dg-do run }
// { dg-output "true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true" }
