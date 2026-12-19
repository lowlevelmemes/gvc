// { dg-do run }
// As V's documentation has it, casting the address of a local to an integer
// that outlives the function keeps the storage.

struct Value {
	value int
}

type Address = uint

type Tagged = string | uint

fn unavailable() !uint {
	return error('unavailable')
}

fn direct(value int) uint {
	local := Value{value}
	return uint(&local.value)
}

fn alias(value int) u64 {
	local := Value{value}
	address := Address(&local.value)
	return u64(address)
}

fn nested(value int) u64 {
	local := Value{value}
	return u64(uint(&local.value))
}

fn tagged(value int) uint {
	local := Value{value}
	t := Tagged(uint(&local.value))
	return t as uint
}

fn fallback(value int) uint {
	local := Value{value}
	return unavailable() or { uint(&local.value) }
}

fn parameter(value Value) uint {
	return uint(&value.value)
}

fn pointer(value int) uint {
	local := Value{value}
	p := &local.value
	return uint(p)
}

fn optional(value int) uint {
	local := Value{value}
	encoded := ?uint(uint(&local.value))
	return encoded or { uint(0) }
}

fn churn(value int) int {
	mut values := [128]int{}
	for i in 0 .. values.len {
		values[i] = value + i
	}
	return values[127]
}

fn main() {
	a := [u64(direct(1)), alias(2), nested(3), u64(tagged(4)), u64(fallback(5)),
		u64(parameter(Value{6})), u64(pointer(7)), u64(optional(8))]
	println(churn(10))
	for x in a {
		println(unsafe { *(&int(x)) })
	}
}

// { dg-output-file "int-address-1.out" }
