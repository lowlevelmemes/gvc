// The functions of the rand module, which give the numbers that the
// official one gives for the same seed.
module main

import rand

fn main() {
	rand.seed([u32(42), 7])
	println(rand.u8())
	println(rand.u16())
	println(rand.u32())
	println(rand.u64())
	println(rand.u8())
	println(rand.u8())
	println(rand.u16())
	println(rand.u32())
	println(rand.i8())
	println(rand.i16())
	println(rand.i32())
	println(rand.int())
	println(rand.i64())
	println(rand.int31())
	println(rand.int63())
	println(rand.u32n(10)!)
	println(rand.u64n(1000)!)
	println(rand.u32_in_range(5, 9)!)
	println(rand.u64_in_range(100, 200)!)
	println(rand.intn(7)!)
	println(rand.i32n(9)!)
	println(rand.i64n(99)!)
	println(rand.int_in_range(-5, 5)!)
	println(rand.i32_in_range(-3, 3)!)
	println(rand.i64_in_range(-100, 100)!)
	println(rand.u32n(4294967295)!)
	println(rand.u64n(18446744073709551615)!)
	println(rand.u32n(2147483648)!)
	println(rand.f32())
	println(rand.f64())
	println(rand.f32cp())
	println(rand.f64cp())
	println(rand.f32n(5)!)
	println(rand.f64n(10)!)
	println(rand.f32_in_range(1, 2)!)
	println(rand.f64_in_range(-1, 1)!)
	println(rand.string(10))
	println(rand.hex(12))
	println(rand.ascii(15))
	println(rand.string_from_set('abc', 8))
	println(rand.ulid_at_millisecond(1700000000000))
	println(rand.bernoulli(0.3)!)
	println(rand.binomial(20, 0.5)!)
	println(rand.exponential(2.0))
	println(rand.normal()!)
	println(rand.normal(mu: 10, sigma: 2)!)
	println(rand.normal_pair()!)
	println(rand.bytes(13)!)
	mut buf := []u8{len: 20}
	rand.read(mut buf)
	println(buf)
	mut b2 := []u8{len: 6}
	rand.fill_buffer_from_set('xyz', mut b2)
	println(b2.bytestr())
	mut a := [1, 2, 3, 4, 5, 6, 7, 8]
	rand.shuffle(mut a)!
	println(a)
	println(rand.shuffle_clone(a, start: 2, end: 6)!)
	println(rand.element(a)!)
	println(rand.choose(a, 3)!)
	println(rand.sample(a, 4))
	u := rand.uuid_v4()
	println(u.len)
	println(u[14])
	println(u[8])
	mut r := rand.new_default(seed_: [u32(1), 2])
	println(r.u64())
	println(r.intn(100)!)
	println(r.f64())
	println(r.string(5))
	rand.set_rng(r)
	println(rand.u32())
	mut cur := rand.get_current_rng()
	println(cur.u16())
	rand.shuffle(mut a, start: 1) or { println(err.msg()) }
	rand.shuffle(mut a, start: 9) or { println(err.msg()) }
	rand.intn(0) or { println(err.msg()) }
	rand.u32_in_range(5, 5) or { println(err.msg()) }
	rand.f64n(-1) or { println(err.msg()) }
	rand.bernoulli(2) or { println(err.msg()) }
	rand.choose(a, 99) or { println(err.msg()) }
	rand.element([]int{}) or { println(err.msg()) }
}

// { dg-do run }
// { dg-output-file "rand-api-1.out" }
