// { dg-do run }
// { dg-output-file "generic-struct-infer-1.out" }

struct Box[T] {
	item T
}

struct Foo[T, U] {
	a T
	b U
}

struct Wrap[T] {
	items []T
}

fn wrap[A](a A) string {
	// In a generic body, as the types of the instance.
	inferred := Box{
		item: a
	}
	return '${inferred.item} ${typeof(inferred).name}'
}

fn main() {
	// A literal of a generic struct without its type arguments takes them
	// from the types of its fields.
	println(wrap(1))
	println(wrap('x'))
	boxes := [Box{
		item: 3
	}]
	println(typeof(boxes).name)
	println(Box{
		item: 2.5
	}.item)
	f := Foo{'two', 2}
	println('${f.a} ${f.b} ${typeof(f).name}')
	g := Foo{
		a: 1
		b: 'one'
	}
	println(typeof(g).name)
	w := Wrap{
		items: [u8(1), 2]
	}
	println(typeof(w).name)
}
