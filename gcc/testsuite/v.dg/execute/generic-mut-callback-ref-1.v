// A function literal given for `fn (mut T)` with a reference type, as
// `fn (mut value &Holder)`, says that T is that reference type, also where
// a reference given to `mut value T` would make T what it refers to, as
// with the official compiler.
struct MutCallbackHolder {
mut:
	value int
}

fn with_mut_callback[T](callback fn (mut T), mut value T) {
	callback(mut value)
}

fn assign_callback_value(mut value MutCallbackHolder) {
	value.value = 11
}

fn forward_mut_callback[T](callback fn (mut T), mut value T) {
	with_mut_callback(callback, mut value)
}

fn main() {
	mut value := MutCallbackHolder{}
	with_mut_callback(fn (mut value MutCallbackHolder) {
		value.value = 9
	}, mut value)
	println(value.value)
	mut heap := &MutCallbackHolder{}
	with_mut_callback(fn (mut value MutCallbackHolder) {
		value.value = 13
	}, mut heap)
	println(heap.value)
	mut ptr := &MutCallbackHolder{}
	with_mut_callback(fn (mut value &MutCallbackHolder) {
		value.value = 17
	}, mut ptr)
	println(ptr.value)
	with_mut_callback(assign_callback_value, mut value)
	println(value.value)
	value.value = 0
	forward_mut_callback(assign_callback_value, mut value)
	println(value.value)
}

// { dg-output-file "generic-mut-callback-ref-1.out" }
