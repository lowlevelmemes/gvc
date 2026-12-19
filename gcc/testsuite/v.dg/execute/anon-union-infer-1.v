// { dg-do run }
// As with the official compiler, an anonymous union literal gives its member
// the type where nothing else does, and the same members the same type.

fn id[T](value T) T {
	return value
}

fn f() u8 {
	return 3
}

fn main() {
	v := id(union { number: 4 })
	println(unsafe { v.number })
	mut w := union { text: 'abc' }
	println(unsafe { w.text })
	w = union { text: 'def' }
	println(unsafe { w.text })
	println(sizeof(v))
	arr := [union { number: 1 }, union { number: 9 }]
	println(arr.len)
	println(unsafe { arr[0].number + arr[1].number })
	m := {
		'a': union { number: 3 }
	}
	println(unsafe { m['a'].number })
	x := union { nested: union { n: i16(5) } }
	println(unsafe { x.nested.n })
	println(sizeof(x))
	e := union {}
	println(e)
	s := struct { inner: union {} }
	println(s.inner)
}

// { dg-output-file "anon-union-infer-1.out" }
