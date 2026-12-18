// As with the official compiler, `for i := a; i <= b; i++` on an unsigned
// i stops after its largest value rather than wrapping around, and the
// same of `i >= b; i--` after zero; other loops wrap as arithmetic does.
fn main() {
	mut seen := []u8{}
	for i := u8(253); i <= u8(255); i++ {
		seen << i
	}
	println(seen)
	seen.clear()
	for i := u8(254); i <= u8(255); i++ {
		if i == 255 {
			continue
		}
		seen << i
	}
	println(seen)
	seen.clear()
	for i := u8(2); i >= u8(0); i-- {
		seen << i
	}
	println(seen)
	mut n := 0
	for i := i8(126); i <= i8(127); i++ {
		n++
		if n > 5 {
			break
		}
	}
	println(n)
}

// { dg-do run }
// { dg-output "\\\[253, 254, 255\\\](\r\n|\n|\r)\\\[254\\\](\r\n|\n|\r)\\\[2, 1, 0\\\](\r\n|\n|\r)6" }
