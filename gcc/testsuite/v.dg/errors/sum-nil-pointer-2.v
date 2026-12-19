// `unsafe { nil }` of a sum type with no variant that is a pointer, or
// with several, is no value of it, which the official compiler makes of
// some variant.
type Two = &int | voidptr | string

type None = int | string

fn main() {
	_ = Two(unsafe { nil }) // { dg-error "cannot use 'nil' as sum type" }
	_ = None(unsafe { nil }) // { dg-error "cannot use 'nil' as sum type" }
}
