// As with the official compiler, an if or a match expression of which a
// branch gives none and the others a T, where nothing else gives its
// type, is a ?T.
module main

fn pick(k int) ?int {
	r := match k {
		1 { 10 }
		2 { 20 }
		else { none }
	}
	return r
}

fn main() {
	c := true
	x := if c { 1 } else { none }
	println(typeof(x).name)
	println(x)
	y := if !c { 'a' } else { none }
	println(y)
	z := if c { none } else { 2.5 }
	println(typeof(z).name)
	println(pick(2))
	println(pick(3))
	v := match 12 {
		12 {
			s := 'b'
			s
		}
		else {
			none
		}
	}
	println(v)
}

// { dg-do run }
// { dg-output "\\?int(\r\n|\n|\r)Option\\(1\\)(\r\n|\n|\r)Option\\(none\\)(\r\n|\n|\r)\\?f64(\r\n|\n|\r)Option\\(20\\)(\r\n|\n|\r)Option\\(none\\)(\r\n|\n|\r)Option\\('b'\\)" }
