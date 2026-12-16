struct Moon {}

struct Mars {}

struct Venus {}

type World = Mars | Moon | Venus

fn (m Mars) dust_storm() bool {
	return true
}

struct Empty {}

struct Node {
	value f64
	left  &Tree
	right &Tree
}

type Tree = Empty | Node

fn sum(tree Tree) f64 {
	return match tree {
		Empty { 0 }
		Node { tree.value + sum(tree.left) + sum(tree.right) }
	}
}

struct Abc {
	val string
}

struct Xyz {
	foo string
}

type Alphabet = Abc | Xyz

type Expr = IntLit(int) | Count(int) | Str(string) | Void

fn describe(e Expr) string {
	return match e {
		Expr.IntLit(n) { 'literal ${n}' }
		Expr.Count(n) { 'count ${n}' }
		Expr.Str(s) { 'string ${s}' }
		Expr.Void { 'void' }
	}
}

type Value = int | string

fn land(w World) string {
	match w {
		Moon { return 'no atmosphere' }
		Mars { return 'light atmosphere' }
		Venus { return 'heavy atmosphere' }
	}
}

fn main() {
	s := World(Moon{})
	println(s.type_name())
	mut w := World(Moon{})
	println(w is Moon)
	w = Mars{}
	mars := w as Mars
	if mars.dust_storm() {
		println('bad weather!')
	}
	if w is Mars {
		println(w.dust_storm())
	}
	println(land(w))
	println(land(Venus{}))
	empty := Tree(Empty{})
	left := Tree(Node{0.2, &empty, &empty})
	leaf := Tree(Node{0.4, &empty, &empty})
	right := Tree(Node{0.3, &empty, &leaf})
	tree := Tree(Node{0.5, &left, &right})
	println(sum(tree))
	x := Alphabet(Abc{'test'})
	if x is Abc {
		println(x.val)
	}
	if x !is Abc {
		println('Not Abc')
	}
	match x {
		Abc { println('abc ${x.val}') }
		Xyz { println(x.foo) }
	}
	e := Expr.Count(3)
	println(describe(e))
	println(describe(Expr.Void))
	println(e is Expr.Count)
	v := Value('v')
	match v {
		string { println('string ${v}') }
		int { println('int') }
	}
	mut vals := []Value{}
	vals << 1
	vals << 'two'
	println(vals.len)
	println(World(Moon{}))
	println(Value(5))
}

// { dg-do run }
// { dg-output-file "sums.out" }
