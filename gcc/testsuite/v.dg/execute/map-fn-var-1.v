// As with the official compiler, a variable that holds a function, given
// to map(), filter(), any() and all(), is called with each element.
fn main() {
	upper := fn (b u8) u8 {
		return if b >= `a` && b <= `z` { b - 32 } else { b }
	}
	println('hello'.bytes().map(upper).bytestr())
	even := fn (n int) bool {
		return n % 2 == 0
	}
	nums := [1, 2, 3, 4]
	println(nums.filter(even))
	println(nums.any(even))
	println(nums.all(even))
	sq := fn (n int) string {
		return (n * n).str()
	}
	println(nums.map(sq))
	captured := 10
	add := fn [captured] (n int) int {
		return n + captured
	}
	println(nums.map(add))
}

// { dg-output-file "map-fn-var-1.out" }
