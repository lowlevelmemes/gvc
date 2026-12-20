// { dg-do run }
// { dg-output-file "lib-zero-value-1.out" }
// Zero values of the structs of the library, and odd arguments of its
// functions, are safe.
import math
import os
import strconv
import time

fn check(name string, f fn ()) {
	defer {
		if msg := recover() {
			println('${name}: ${msg}')
		}
	}
	f()
	println('${name}: no panic')
}

fn main() {
	check('os.CommandArgs', fn () {
		mut c := os.CommandArgs{}
		println('${c.read_line().len} ${c.eof}')
		c.close() or { println(err) }
	})
	check('time.Ticker', fn () {
		mut t := time.Ticker{}
		t.stop()
	})
	check('time.Timer', fn () {
		mut t := time.Timer{}
		t.stop()
	})
	for n in [min_int, -5, -1, 0, 1, 3, max_int] {
		println(strconv.f64_to_str(1234.5678, n))
		println(strconv.f32_to_str(f32(0.25), n))
	}
	println(strconv.f64_to_str_pad(1234.5678, -3))
	println([]int{}.repeat(max_int).len)
	for n in [i64(0), 1, 15, 16, 4611686018427387903, 4611686018427387904, 9223372030926249000,
		9223372036854775807] {
		println(math.sqrti(n))
	}
	println(math.log_factorial(math.inf(1)))
	println(math.log_factorial(-1) == -math.max_f64)
	println(math.log_factorial(5) == math.log(120) || math.alike(math.log_factorial(5), math.log(120)))
}
