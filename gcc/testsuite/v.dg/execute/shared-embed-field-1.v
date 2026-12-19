// Shared fields promoted from an embedded struct lock themselves as others
// do, and are locked under the name that tells the embedded struct.
struct Service {
mut:
	entries shared map[string]int
}

struct App {
	Service
mut:
	n int
}

struct Top {
mut:
	app App
}

fn main() {
	mut t := Top{}
	t.app.entries['a'] = 1
	t.app.entries['a']++
	t.app.entries['b'] += 4
	println(t.app.entries['a'])
	println(t.app.entries.len)
	println('b' in t.app.entries)
	t.app.entries.delete('a')
	println(t.app.entries.keys())
	lock t.app.Service.entries {
		t.app.Service.entries['c'] = 1
		t.app.entries['d'] = 2
		println(t.app.entries.len)
	}
	println(t.app.Service.entries.len)
	shared x := t.app.entries
	x['e'] = 3
	println(t.app.entries.keys())
}

// { dg-output-file "shared-embed-field-1.out" }
