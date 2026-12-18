// { dg-output-file "fn-type-is-1.out" }
// Function types are their signatures in compile-time type checks.
type Cb = fn (int) int

type Other = fn (string) int

fn kind[T](v T) string {
	$if T is Cb {
		return 'Cb'
	} $else $if T is Other {
		return 'Other'
	}
	return 'neither'
}

fn twice(x int) int {
	return 2 * x
}

fn size(s string) int {
	return s.len
}

fn main() {
	println(kind(twice))
	println(kind(size))
	println(kind(Cb(twice)))
	println(kind(1))
}
