// As with the official compiler, an or block or an if guard on the lookup
// of an element that is an option unwraps the option too: a missing key
// and a none take the or block or the else branch; an or block that gives
// none keeps the option.
module main

fn main() {
	mut m := map[string]?string{}
	m['present'] = ?string('xyz')
	m['none'] = ?string(none)
	println(m['missing'] or { 'abc' })
	println(m['present'] or { 'abc' })
	println(m['none'] or { 'abc' })
	for key in ['present', 'none', 'absent'] {
		if v := m[key] {
			println('${key}: ${v}')
		} else {
			println('${key}: -')
		}
	}
	arr := [?int(1), ?int(none)]
	println(arr[0] or { -1 })
	println(arr[1] or { -1 })
	println(arr[5] or { -1 })
	println(m['present'])
	n := map[string]?int{}
	value := n['missing'] or { none }
	println(value)
}

// { dg-do run }
// { dg-output "abc(\r\n|\n|\r)xyz(\r\n|\n|\r)abc(\r\n|\n|\r)present: xyz(\r\n|\n|\r)none: -(\r\n|\n|\r)absent: -(\r\n|\n|\r)1(\r\n|\n|\r)-1(\r\n|\n|\r)-1(\r\n|\n|\r)Option\\('xyz'\\)(\r\n|\n|\r)Option\\(none\\)" }
