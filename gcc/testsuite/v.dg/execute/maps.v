fn main() {
	mut m := map[string]int{}
	m['one'] = 1
	m['two'] = 2
	println(m['one'])
	println(m['bad_key'])
	println('bad_key' in m)
	println(m.keys())
	m.delete('two')
	println(m)
	numbers := {
		'one': 1
		'two': 2
	}
	println(numbers)
	sm := {
		'abc': 'xyz'
	}
	println(sm['bad_key'])
	intm := {
		1: 1234
		2: 5678
	}
	println(intm[3])
	val := intm[3] or { -1 }
	println(val)
	if v := sm['abc'] {
		println('the map value for that key is: ${v}')
	}
	mut data := map[string][]int{}
	key := 'odd'
	if _ := data[key] {
		data[key] << 5
	} else {
		data[key] = [1]
	}
	data[key] << 3
	println(data)
	mut nested := map[string]map[string]int{}
	nested['greet'] = {
		'Hello': 1
	}
	nested['code']['orange'] = 123
	println(nested)
	mut counts := map[string]int{}
	for w in 'a b a c b a'.split(' ') {
		counts[w]++
	}
	println(counts)
	println(counts.len)
	println(numbers.values())
	arr := [1, 2, 3]
	x := arr[999] or { 42 }
	println(x)
	mut cl := numbers.clone()
	cl['three'] = 3
	println(numbers.len)
	println(cl.len)
	println({
		'a': 1
	} == {
		'a': 1
	})
}

// { dg-do run }
// { dg-output-file "maps.out" }
