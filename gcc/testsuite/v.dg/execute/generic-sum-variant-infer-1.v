// { dg-do run }
// { dg-output-file "generic-sum-variant-infer-1.out" }

struct Empty {}

struct Node[T] {
	value T
	next  &Chain[T]
}

type Chain[T] = Empty | Node[T]

fn get[T](chain Chain[T]) T {
	return match chain {
		Empty { T(0) }
		Node[T] { chain.value }
	}
}

fn depth[T](chain Chain[T]) int {
	return match chain {
		Empty { 0 }
		Node[T] { 1 + depth(*chain.next) }
	}
}

fn main() {
	// A variant of a generic sum gives the type arguments of the sum.
	end := Chain[f64](Empty{})
	chain := Node{0.2, &end}
	println(get(chain))
	c := Chain[f64](chain)
	two := Node{1.5, &c}
	println(depth(two))
	iend := Chain[int](Empty{})
	println(get(Node{7, &iend}))
}
