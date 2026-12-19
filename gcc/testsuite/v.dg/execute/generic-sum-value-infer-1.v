// As with the official compiler, the type arguments of a generic sum type
// parameter are inferred from a value of a variant that mentions them: `T`
// itself, or `fn () T`, that of the same kind first.
type DemoType[T] = T | fn () T

type AliasV[T] = string | int | T

fn kind[T](data DemoType[T]) string {
	return typeof(data).name
}

fn takes[T](value AliasV[T]) string {
	_ = value
	return T.name
}

fn main() {
	println(kind('test string'))
	println(kind(fn () string {
		return 'x'
	}))
	println(kind(5))
	println(takes(5))
	println(takes(true))
}

// { dg-output-file "generic-sum-value-infer-1.out" }
