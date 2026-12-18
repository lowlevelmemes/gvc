// As with the official compiler, a reference to a value of a type with a
// str() of its own prints with `&` on its own and as a field, but not as
// an element of an array or a map; and str() of a reference to a value
// whose str() takes a value is `&` and what that gives.
struct PtrStr {
	age int = 222
}

fn (n &PtrStr) str() string {
	return 'p${n.age}'
}

struct ValStr {
	age int = 333
}

fn (n ValStr) str() string {
	return 'v${n.age}'
}

struct Holder {
	p &PtrStr = unsafe { nil }
}

fn main() {
	a := &PtrStr{}
	b := &ValStr{}
	println('${a} ${b}')
	println([a])
	println([b])
	mut m := map[string]&PtrStr{}
	m['x'] = a
	println(m)
	println(Holder{
		p: a
	})
	println('${a.str()} ${b.str()}')
	bs := [b, b]
	println(bs.map(it.str()))
	c := ValStr{}
	println(c.str())
}

// { dg-do run }
// { dg-output-file "ref-custom-str-1.out" }
