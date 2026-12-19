// As V's documentation has it, an alias of a reference has methods of its
// own, which a call finds before those of what it refers to, also through
// another alias of it, as with the official compiler.
struct Bar {
	n int
}

type BarHandle = &Bar

type ChainBarHandle = BarHandle

fn (b &Bar) put(s string) string {
	return 'Bar.put(${s})'
}

fn (h BarHandle) put(s string) string {
	return 'BarHandle.put(${s})'
}

fn (h ChainBarHandle) put(s string) string {
	return 'ChainBarHandle.put(${s})'
}

fn (h BarHandle) raw() &Bar {
	return &Bar(h)
}

fn main() {
	h := BarHandle(&Bar{
		n: 3
	})
	println(h.put('x'))
	println(h.raw().put('y'))
	println(h.raw().n)
	c := ChainBarHandle(h)
	println(c.put('z'))
}

// { dg-output-file "ptr-alias-method-1.out" }
