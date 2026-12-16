const base_map = {
	'a': 4
	'b': 5
}

fn main() {
	foo := {
		...base_map
		'b': 88
		'c': 99
	}
	println(foo)
	mut m := map[string]map[string]int{}
	m['code']['orange'] = 123
	println(m)
	mm := {
		'abc': 'def'
	}
	if v := mm['abc'] {
		println('the map value for that key is: ${v}')
	}
	val := mm['bad_key'] or { 'missing' }
	println(val)
	mut data := map[string][]int{}
	data['odd'] << 1
	data['odd'] << 3
	println(data)
	mut counts := map[string]int{}
	for w in 'a b a c a'.split(' ') {
		counts[w]++
	}
	println(counts)
	for k, v in counts {
		println('${k}=${v}')
	}
	println(counts.keys())
	println('a' in counts)
	println('z' !in counts)
	a := 1
	b := 2
	result := match (a << 4) | b {
		18 { 'ok' }
		else { 'else' }
	}
	println(result)
	c := `v`
	typ := match c {
		`0`...`9` { 'digit' }
		`A`...`Z` { 'uppercase' }
		`a`...`z` { 'lowercase' }
		else { 'other' }
	}
	println(typ)
	match true {
		2 > 4 { println('if') }
		2 == 2 { println('else if2') }
		else { println('else') }
	}
}

// { dg-do run }
// { dg-output-file "maps2.out" }
