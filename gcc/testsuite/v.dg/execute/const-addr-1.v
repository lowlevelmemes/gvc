// { dg-do run }
// { dg-output-file "const-addr-1.out" }

const foo = u32(1)
const bar = u32(2)
const name = 'v'
const keys = [&foo, &bar]!

struct Holder {
mut:
	p &u32
}

fn show(p &string) {
	println(*p)
}

fn main() {
	// & of a constant is its address, the same each time.
	println(keys[0] == &foo)
	println(&foo == &foo)
	println(&foo == &bar)
	println(*keys[1])
	show(&name)
	h := Holder{
		p: &foo
	}
	println(*h.p)
	println(h.p == &foo)
}
