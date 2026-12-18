// { dg-do run }
// { dg-output-file "embed-arg-upcast-1.out" }

struct Node {
	name string
}

struct Styled {
	Node
	style int
}

struct Metrics {
	Styled
	margin int
}

struct Tag {
	id int
}

struct Tagged {
	Tag
	Node
}

fn node_name(n &Node) string {
	return n.name
}

fn style(n &Styled) int {
	return n.style + node_name(n).len
}

fn node_value_name(n Node) string {
	return n.name
}

fn (n &Node) rename(s string) Node {
	return Node{
		name: n.name + s
	}
}

fn main() {
	// A call passes a struct, or a reference to one, where one that it
	// embeds, maybe through others, is expected.
	m := &Metrics{
		Styled: Styled{
			Node:  Node{
				name: 'box'
			}
			style: 7
		}
	}
	println(node_name(m))
	println(style(m))
	println(node_value_name(*m))
	t := &Tagged{
		Tag:  Tag{
			id: 3
		}
		Node: Node{
			name: 'second'
		}
	}
	println(node_name(t))
	println(t.rename('!').name)
}
