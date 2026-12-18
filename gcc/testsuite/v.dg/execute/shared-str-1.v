// A shared field prints as what it holds, as with the official compiler.
struct Aa {
	a shared []int
	m shared map[string]int
}

fn main() {
	x := Aa{
		a: [1, 2]
		m: {
			'k': 3
		}
	}
	println(x)
	println(x.str() == 'Aa{\n    a: [1, 2]\n    m: {\'k\': 3}\n}')
}

// { dg-do run }
// { dg-output "Aa\\\{(\r\n|\n|\r)    a: \\\[1, 2\\\](\r\n|\n|\r)    m: \\\{'k': 3\\\}(\r\n|\n|\r)\\\}(\r\n|\n|\r)true" }
