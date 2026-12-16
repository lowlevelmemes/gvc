enum Color {
	red
	green
	blue
}

fn is_red_or_blue(c Color) bool {
	return match c {
		.red, .blue { true }
		.green { false }
	}
}

fn main() {
	a := 10
	b := 20
	if a < b {
		println('${a} < ${b}')
	} else if a > b {
		println('${a} > ${b}')
	} else {
		println('${a} == ${b}')
	}
	num := 777
	s := if num % 2 == 0 { 'even' } else { 'odd' }
	println(s)
	os := 'windows'
	match os {
		'darwin' { println('macOS.') }
		'linux' { println('Linux.') }
		else { println(os) }
	}
	number := 2
	t := match number {
		1 { 'one' }
		2 { 'two' }
		else { 'many' }
	}
	println(t)
	match true {
		2 > 4 { println('if') }
		3 == 4 { println('else if') }
		2 == 2 { println('else if2') }
		else { println('else') }
	}
	c := `v`
	typ := match c {
		`0`...`9` { 'digit' }
		`A`...`Z` { 'uppercase' }
		`a`...`z` { 'lowercase' }
		else { 'other' }
	}
	println(typ)
	mut color := Color.red
	color = .green
	println(color)
	println(is_red_or_blue(color))
	println(int(Color.blue))
	numbers := [1, 2, 3, 4, 5]
	for n in numbers {
		print(n)
	}
	println('')
	names := ['Sam', 'Peter']
	for i, name in names {
		println('${i}) ${name}')
	}
	mut nums := [0, 1, 2]
	for mut n in nums {
		n++
	}
	println(nums)
	m := {
		'one': 1
		'two': 2
	}
	for key, value in m {
		println('${key} -> ${value}')
	}
	for i in 0 .. 5 {
		print(i)
	}
	println('')
	mut sum := 0
	mut i := 0
	for i <= 100 {
		sum += i
		i++
	}
	println(sum)
	mut n := 0
	for {
		n += 2
		if n >= 10 {
			break
		}
	}
	println(n)
	for j := 0; j < 10; j += 2 {
		if j == 6 {
			continue
		}
		print(j)
	}
	println('')
	outer: for k := 4; true; k++ {
		println(k)
		for {
			if k < 7 {
				continue outer
			} else {
				break outer
			}
		}
	}
	x := 5
	println(x in [1, 3, 5])
	println(x !in [1, 3, 5])
	println('one' in m)
	println(3 in numbers)
}

// { dg-do run }
// { dg-output-file "control.out" }
