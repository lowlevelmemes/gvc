// The default of a type, as the official compiler gives it: the field
// defaults of structs through nested fixed arrays, the first variant of a
// sum, the elements of arrays made with len:, missing map keys and shared
// globals.
module main

enum Small as u8 {
	one = 1
	two
}

struct Item {
	value int = 42
	st    Small
}

struct Box[T] {
	value T = T(42)
}

type Single = Item | int
type Pair = [2]Item | int

struct Holder {
	single Single
	pair   Pair
	boxes  [2][2]Box[int]
	smalls [2]Small
}

struct Req {
	name string @[required]
	n    int = 3
}

__global counter int

struct Counted {
mut:
	list []int = counted()
}

fn counted() []int {
	counter++
	return [counter]
}

__global g_smalls shared [2]Small
__global g_nested shared [2][2]Small

fn main() {
	grid := [2][2]Item{}
	println('${grid[1][1].value} ${grid[1][1].st}')
	cube := [2][2][2]Item{}
	println(cube[1][0][1].value)
	h := Holder{}
	println((h.single as Item).value)
	println((h.pair as [2]Item)[1].value)
	println(h.boxes[1][0].value)
	println(h.smalls)
	rows := [][2]Item{len: 2}
	println(rows[1][1].value)
	m := map[string]Item{}
	println(m['missing'].value)
	mp := map[int][2]Item{}
	println(mp[3][1].st)
	rlock g_smalls {
		println(g_smalls)
	}
	rlock g_nested {
		println(g_nested)
	}
	reqs := map[string]Req{}
	println(reqs['none'].n)
	mut cs := []Counted{len: 3}
	println('${counter} ${cs[0].list} ${cs[2].list}')
	cs[0].list << 9
	println('${cs[0].list} ${cs[1].list}')
}

// { dg-do run }
// { dg-output-file "default-values-1.out" }
