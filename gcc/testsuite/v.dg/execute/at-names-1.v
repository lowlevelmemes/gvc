// @FN, @METHOD, @STRUCT and @LOCATION of static functions, generic methods and
// function literals.
// { dg-do run }
// { dg-output-file "at-names-1.out" }

struct Aa {}

fn Aa.make() string {
	return '${@FN} ${@METHOD} ${@STRUCT} ${@LOCATION.all_after_last(", ")}'
}

struct Bx[T] {
	v T
}

fn (b Bx[T]) get() string {
	return '${@FN} ${@METHOD} ${@STRUCT} ${@LOCATION.all_after_last(", ")}'
}

fn Bx.of[T](v T) string {
	return '${@FN} ${@METHOD} ${@STRUCT}'
}

fn (a &Aa) byref() string {
	return '${@FN} ${@METHOD} ${@STRUCT} ${@LOCATION.all_after_last(", ")}'
}

fn plain() string {
	f := fn () string {
		return '${@FN} ${@METHOD} ${@STRUCT} ${@LOCATION.all_after_last(", ")}'
	}
	return '${@FN} ${@METHOD} "${@STRUCT}" ${f()}'
}

fn main() {
	println(Aa.make())
	println(Bx[int]{1}.get())
	println(Bx.of(3))
	println((&Aa{}).byref())
	println(plain())
}
