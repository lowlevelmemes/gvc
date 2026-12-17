// The functions of the rand module that call the module's own u64(), u32(),
// f32() and f64() give pseudo random numbers, not zeros.
import rand

fn main() {
	rand.seed([u32(7), 11])
	mut ints := 0
	mut floats := 0
	mut in_range := true
	for _ in 0 .. 100 {
		n := rand.intn(1000) or { -1 }
		if n > 0 {
			ints++
		}
		r := rand.int_in_range(10, 20) or { -1 }
		in_range = in_range && r >= 10 && r < 20
		f := rand.f64()
		if f > 0.0 && f < 1.0 {
			floats++
		}
	}
	println('${ints > 90} ${floats > 90} ${in_range} ${rand.int() != rand.int()}')
}

// { dg-do run }
// { dg-output-file "rand-values-1.out" }
