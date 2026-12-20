// { dg-do run }
// { dg-output-file "closure-many-1.out" }
// The memory of closures comes in regions that grow: each closure finds its
// own function and variables in all of them, also after collections.

struct Item {
	n int
	s string
}

fn item(n int) Item {
	return Item{n, n.str()}
}

fn main() {
	mut fs := []fn (int) int{}
	for i in 0 .. 60000 {
		x := item(i)
		if i % 2 == 0 {
			fs << fn [x] (k int) int {
				return if x.s == x.n.str() { x.n + k } else { -1 }
			}
		} else {
			fs << fn [x, i] (k int) int {
				return if x.s == i.str() { i * k } else { -1 }
			}
		}
		if i % 20000 == 0 {
			gc_collect()
		}
	}
	gc_collect()
	mut bad := 0
	for i, f in fs {
		want := if i % 2 == 0 { i + 3 } else { i * 3 }
		if f(3) != want {
			bad++
		}
	}
	println('${fs.len} closures, ${bad} wrong')
}
