// The Zipf distribution of the rand module draws the numbers that the
// official one draws from the same seed, and refuses the same settings.
module main

import rand

fn main() {
	rand.seed([u32(3), 4])
	mut zs := []int{}
	for _ in 0 .. 10 {
		zs << rand.zipf(rand.ZipfConfig{ s: 1.3, n: 20 }) or { -1 }
	}
	println(zs)
	mut rng := rand.new_default(seed_: [u32(5), 6])
	mut z := rng.new_zipf(rand.ZipfConfig{ s: 2.0, v: 3.0, n: 100 }) or { panic(err) }
	mut ws := []int{}
	for _ in 0 .. 10 {
		ws << z.next()
	}
	println(ws)
	rand.zipf(rand.ZipfConfig{ s: 0 }) or { println(err) }
	rand.zipf(rand.ZipfConfig{ v: 0.5 }) or { println(err) }
	rand.zipf(rand.ZipfConfig{ n: 0 }) or { println(err) }
}

// { dg-do run }
// { dg-output-file "rand-zipf-1.out" }
