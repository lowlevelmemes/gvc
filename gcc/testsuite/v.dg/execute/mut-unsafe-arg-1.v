// As with the official compiler, the value of an unsafe block passed as a
// `mut` argument is a value of its own, which a `mut` reference parameter
// may change what it refers to through.
struct Context {
mut:
	value int
}

fn update(mut context &Context) {
	context.value++
}

type Handle = voidptr

fn has_storage(mut handle Handle) bool {
	return unsafe { &handle } != unsafe { nil }
}

fn main() {
	mut context := &Context{
		value: 41
	}
	ctx := voidptr(context)
	update(mut unsafe { &Context(ctx) })
	println(context.value)
	println(has_storage(mut unsafe { Handle(nil) }))
	println(has_storage(mut unsafe { voidptr(nil) }))
}

// { dg-output-file "mut-unsafe-arg-1.out" }
