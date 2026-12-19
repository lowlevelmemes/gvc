// { dg-do compile }
// The name that a condition `T is &V` binds is only known in its branch.

fn f[T](x T) string {
	$if T is &V {
		return typeof[V]().name
	} $else {
		return typeof[V]().name // { dg-error "unknown type .V." }
	}
}

fn main() {
	println(f(1))
}
