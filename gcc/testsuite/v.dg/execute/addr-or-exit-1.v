// As with the official compiler, `&` takes the address of what an option
// holds where its or-block exits, as of an element of an array found.
struct Bar {
	name string
}

struct Foo {
	bars []Bar
}

struct Fields {
mut:
	entry ?Bar
}

fn (f Foo) find(i int) ?&Bar {
	return &f.bars[i] or { return none }
}

fn read(b &Bar) string {
	return b.name
}

fn entry_name(fields Fields) !string {
	return read(&(fields.entry or { return error('missing entry') }))
}

fn main() {
	foo := Foo{
		bars: [Bar{'a'}, Bar{'b'}]
	}
	bar := foo.find(1) or { panic('not found') }
	println(bar.name)
	mut fields := Fields{}
	println(entry_name(fields) or { err.msg() })
	fields.entry = Bar{'c'}
	println(entry_name(fields) or { err.msg() })
}

// { dg-output-file "addr-or-exit-1.out" }
