// Numbers keep their values where they are looked for, compared with others,
// and looped to, and the value of a match is as wide as its branches are.
// { dg-do run }
// { dg-output-file "number-values-1.out" }

fn pick(n int) int {
	return if arguments().len > 5 { 0 } else { n }
}

fn main() {
	// Cut to a byte, or to 32 bits, these would be elements.
	x := 0x41414141
	b := [u8(65), 66]
	println('${x in b} ${b.index(x)} ${b.last_index(x)} ${b.contains(x)}')
	println('${x in [u8(65), 66]} ${66 in b} ${u64(66) in b}')
	y := i64(0x4100000041)
	i := [i32(65)]!
	println('${y in i} ${i.index(y)} ${i.contains(y)} ${int(65) in i}')
	n := pick(-1)
	u := [u64(0xffffffffffffffff)]
	println('${n in u} ${u.index(n)}')

	// Runes are 32 bits wide, and an int is not.
	r := rune(0x41)
	w := pick(0x100000041)
	println('${r == w} ${r < w} ${w > r} ${w == r}')
	println('${r < pick(-5000000000)} ${u32(1) < n} ${n < u32(1)}')

	// A negative end is before every start.
	mut rounds := 0
	for k in u64(0) .. n {
		rounds += 1 + int(k)
		if rounds > 10 {
			break
		}
	}
	for k in u8(250) .. n {
		rounds += 1 + int(k)
	}
	println(rounds)
	for k in i8(1) .. u8(4) {
		rounds += int(k)
	}
	println(rounds)

	// The branches of a match, in any order.
	big := i64(0x4242424242)
	small := u8(65)
	m1 := match pick(1) {
		5 { small }
		else { big }
	}
	println('${typeof(m1).name} ${m1}')
	m2 := match pick(1) {
		5 { small }
		1 { i16(-300) + pick(0) }
		else { big }
	}
	println('${typeof(m2).name} ${m2}')
	m3 := match pick(1) {
		5 { big }
		else { small }
	}
	println('${typeof(m3).name} ${m3}')
	m4 := match pick(1) {
		5 { small }
		else { 2.5 }
	}
	println('${typeof(m4).name} ${m4}')
	half := f32(0.5)
	m5 := match pick(1) {
		5 { half }
		else { f64(0.1) * pick(1) }
	}
	println('${typeof(m5).name} ${m5}')

	// A byte with literals that are bytes is one in an if.
	name := 'a-b'
	s := name.bytes().map(if it == `-` { `_` } else { it })
	println('${typeof(s).name} ${s.bytestr()}')

	// A byte is a char, which is ordered as a number.
	mut c := char(1)
	c = small
	println('${c == small} ${c < 66} ${c > 65} ${int(c)}')
}
