struct Point {
	x int
	y int
}

fn (p Point) str() string {
	return 'P(${p.x}, ${p.y})'
}

fn main() {
	s := 'Hello, World'
	println(s.len)
	println(s.to_upper())
	println(s.to_lower())
	println(s[0..5])
	println(s.contains('World'))
	println(s.starts_with('Hell'))
	println(s.ends_with('ld'))
	println(s.replace('World', 'V'))
	println(s.split(', '))
	println(s.index('o') or { -1 })
	println(s.last_index('o') or { -1 })
	println('  trim me  '.trim_space() + '|')
	println('abc'.repeat(3))
	println('a,b,,c'.split(','))
	println(['x', 'y', 'z'].join('-'))
	println('42'.int() + 1)
	println('3.5'.f64() * 2)
	println(s[1])
	println(s[1].ascii_str())
	x := 255
	f := 3.14159
	println('${x:x} ${x:X} ${x:o} ${x:b} ${x:5} ${x:-5}| ${x:05}')
	println('${f:.2} ${f:8.3}| ${f:-8.3}| ${f:e}')
	println('${s:20}|')
	println('${s:-20}|')
	p := Point{1, 2}
	println('point: ${p}')
	println(p)
	mut sb := []string{}
	for c in 'héllo'.runes() {
		sb << c.str()
	}
	println(sb)
	println('héllo'.len)
	println('héllo'.runes().len)
	println('abc' < 'abd')
	println('abc' == 'abc')
	println('b' > 'a')
	r := `€`
	println(r)
	println(r.str().len)
	println('${1 + 2} and ${'nested'}')
	println('a\tb\nc')
	println(r'raw\n')
	println('it\'s')
	println("double 'quotes'")
	n := 10
	println('${n}%')
	println('${n > 5}')
	println(s.bytes()[..3])
	println('hello world foo'.fields())
	println('Abc'.capitalize())
	println('x'.is_upper())
	println('  x '.trim_left(' ') + '|')
	println('[abc]'.trim('[]'))
	println('hello'.reverse())
	println('a-b-c'.split_nth('-', 2))
	println('hello'.count('l'))
	println('%d'.len)
	big := u64(18446744073709551615)
	println(big)
	println(i64(-9223372036854775807) - 1)
	println(f32(1.5))
	println(0.1 + 0.2)
	println(1e20)
	println(1.0 / 3.0)
	println(-0.0)
	println(100.0)
	println(123456789.0)
	println(1e-5)
}

// { dg-do run }
// { dg-output-file "strings.out" }
