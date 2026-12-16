fn main() {
	x := 123.4567
	println('[${x:.2}]')
	println('[${x:10}]')
	println('[${int(x):-10}]')
	println('[${int(x):010}]')
	println('[${int(x):+05}]')
	println('[${x:+08.2f}]')
	println('[${x:-+010.2f}]')
	println('[${int(x):b}]')
	println('[${int(x):o}]')
	println('[${int(x):X}]')
	println('[${10.0000:.2}]')
	println('[${10.0000:.2f}]')
	println('[${'abc':3r}]')
	println('[${'abc':3R}]')
	w := 8
	println('[${'hi':(w)}]')
	p := 3
	println('[${x:(w).(p)f}]')
	println('${1.25:.1e}')
	println('0xc3'.int())
	println('0o10'.int())
	println('0b1111_0000_1010'.int())
	println('-0b1111_0000_1010'.int())
	println('1_000'.int())
}

// { dg-do run }
// { dg-output-file "fmt.out" }
