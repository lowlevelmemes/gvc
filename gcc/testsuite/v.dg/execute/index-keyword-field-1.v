// `m[x.type]`, of a field named after a keyword, is an index, not type
// arguments, as with the official compiler.
struct Node {
	type string
}

type Actions = map[string]int

fn main() {
	n := Node{'leaf'}
	actions := Actions({
		'leaf': 3
	})
	if a := actions[n.type] {
		println(a)
	}
	println(actions[n.type] + 1)
	m := {
		'leaf': 'x'
	}
	println(m[n.type])
}

// { dg-output-file "index-keyword-field-1.out" }
