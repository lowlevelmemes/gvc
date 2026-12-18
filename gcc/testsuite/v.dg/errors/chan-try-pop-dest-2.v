// try_pop takes storage of the element type only.
fn main() {
	bytes := chan [4]u8{cap: 1}
	mut small := u8(0)
	_ = bytes.try_pop(mut small) // { dg-error "cannot use 'u8' as '\\\[4\\\]u8' in argument" }
	numbers := chan int{cap: 1}
	value := 0
	_ = numbers.try_pop(mut value) // { dg-error "'value' is immutable" }
}
