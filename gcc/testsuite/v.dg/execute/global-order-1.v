// Globals are initialized before what reads them in its initializer, also in
// the functions that it calls.
// { dg-do run }

struct Item {
	n int
}

const early = item_number()

__global first = item_number() + 1
__global second = names.len
__global item = &Item{
	n: 4
}
__global names = ['a', 'b', last]

const last = 'c'

fn item_number() int {
	return item.n
}

fn main() {
	assert early == 4
	assert first == 5
	assert second == 3
	assert names == ['a', 'b', 'c']
}
