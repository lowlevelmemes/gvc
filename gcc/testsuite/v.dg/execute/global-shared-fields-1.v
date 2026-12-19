// As with the official compiler, a global struct without an initializer
// starts out as `T{}` does, with locks of its own for its shared fields.
@[has_globals]
module main

struct Item {
mut:
	x int
}

struct Fields {
mut:
	sm    shared map[string]int
	sa    shared []int
	item  shared Item
	items []shared Item
}

__global reg Fields

fn main() {
	lock reg.sm {
		reg.sm['a'] = 1
	}
	lock reg.sa {
		reg.sa << 2
	}
	lock reg.item {
		reg.item.x = 3
	}
	reg.items << Item{
		x: 4
	}
	a := rlock reg.sm {
		reg.sm['a']
	}
	b := rlock reg.sa {
		reg.sa.len
	}
	c := rlock reg.item {
		reg.item.x
	}
	d := rlock reg.items[0] {
		reg.items[0].x
	}
	println('${a} ${b} ${c} ${d}')
}

// { dg-output-file "global-shared-fields-1.out" }
