// A reference passed as the mut argument of an interface method is passed
// as it is, as to other functions.
struct Node {
mut:
	val  int
	name string
	fs   &Fs = unsafe { nil }
}

interface Fs {
mut:
	link(&Node, string, mut Node) ?&Node
}

struct Tmp {
	id int
}

fn (mut t Tmp) link(parent &Node, path string, mut old Node) ?&Node {
	old.val += 1
	return &Node{
		val:  old.val + parent.val
		name: path
	}
}

fn main() {
	mut tmp := &Tmp{1}
	mut p := &Node{
		val: 10
	}
	p.fs = tmp
	mut o := &Node{
		val: 5
	}
	n := p.fs.link(p, 'hello', mut o) or { panic('none') }
	println(o.val)
	println(n.val)
	println(n.name)
}

// { dg-do run }
// { dg-output-file "iface-mut-ref.out" }
