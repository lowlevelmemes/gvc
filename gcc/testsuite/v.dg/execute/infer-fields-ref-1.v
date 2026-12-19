// { dg-do run }
// The fields given for a reference to a generic struct, also as a variadic
// argument, give its type parameters, as V's documentation has it for structs.

struct Resp[T] {
	data T
}

type RespRef = &Resp[int]

fn take[U](r &Resp[U]) &Resp[U] {
	return r
}

fn read[U](r &Resp[U]) U {
	return r.data
}

fn read_alias(r RespRef) int {
	return r.data
}

fn first[T](items ...&Resp[T]) T {
	return items[0].data
}

fn second[T](items ...&Resp[T]) T {
	return items[1].data
}

fn first_int(items ...&Resp[int]) int {
	return items[0].data
}

fn main() {
	println(take(data: 42))
	println(read(data: 'x'))
	println(read_alias(data: 43))
	println(first(data: 1.5))
	println(first_int(data: 46))
	b := &Resp[int]{
		data: 47
	}
	println(second(data: 45, b))
}

// { dg-output-file "infer-fields-ref-1.out" }
