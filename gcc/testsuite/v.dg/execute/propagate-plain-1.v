// { dg-do run }
// { dg-options "-w" }
// { dg-output-file "propagate-plain-1.out" }
// `!' and `?' after what cannot fail but is no call do nothing.

fn bits(n u32) !u32 {
	if n > 9 {
		return error('too many')
	}
	return n
}

fn read(n u32) !int {
	return int(bits(n)!)!
}

fn main() {
	println(read(3) or { -1 })
	println(read(30) or { -1 })
	x := u8(7)
	y := int(x)!
	z := int(x)?
	println(y + z)
	println((1 + 2)!)
	println('abc'.len!)
}
