// `mut &value` passes a mutable pointer parameter temporary storage:
// changes through it reach the value, rebinding it does not.  A pointer
// variable passed as `mut` is rebound.
struct Node {
mut:
	val int
}

fn bump(mut p &Node) {
	p.val++
	p = unsafe { nil }
}

fn main() {
	mut n := Node{
		val: 41
	}
	bump(mut &n)
	println(n.val)
	mut m := &Node{
		val: 1
	}
	keep := m
	bump(mut m)
	println(keep.val)
	println(m == unsafe { nil })
}

// { dg-do run }
// { dg-output-file "mut-ptr-arg.out" }
