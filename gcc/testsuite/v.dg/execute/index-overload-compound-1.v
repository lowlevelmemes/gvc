// { dg-output-file "index-overload-compound-1.out" }
// Compound assignments through overloaded `[]` and `[]=`, the index
// evaluated once.
struct IntList {
mut:
	values []int
}

fn (l IntList) [] (index int) int {
	println('get ${index}')
	return l.values[index]
}

fn (mut l IntList) []= (index int, value int) {
	println('set ${index} ${value}')
	l.values[index] = value
}

fn idx() int {
	println('idx')
	return 1
}

fn main() {
	mut list := IntList{
		values: [3, 5, 8]
	}
	list[idx()] += 7
	println(list.values)
	list[0] *= 4
	println(list.values)
	list[2] -= 1
	println(list.values)
}
