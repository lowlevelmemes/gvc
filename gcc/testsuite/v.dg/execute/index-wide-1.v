// { dg-do run }
// { dg-output-file "index-wide-1.out" }
// An index, a bound or a length that an int does not hold is out of range,
// also a constant one of a fixed array, and is not cut off.

const big = u64(0xfffffffffffffff0)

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
	check('fixed constant', fn () {
		a := [1, 2, 3]!
		println(a[big])
	})
	check('fixed constant store', fn () {
		mut a := [1, 2, 3]!
		a[big] = 5
		println(a)
	})
	check('fixed', fn () {
		a := [1, 2, 3]!
		i := (i128(1) << 64) + 1
		println(a[i])
	})
	check('array', fn () {
		a := [1, 2, 3]
		i := (i128(1) << 64) + 1
		println(a[i] or { -1 })
		println(a[i])
	})
	check('array store', fn () {
		mut a := [1, 2, 3]
		i := (u128(1) << 64) + 1
		a[i] = 5
		println(a)
	})
	check('string', fn () {
		i := (u128(1) << 64) + 1
		println('abc'[i] or { `-` })
		println('abc'[i])
	})
	check('slice', fn () {
		a := [1, 2, 3]
		i := (i128(1) << 64) + 1
		println(a[..i])
	})
	check('length', fn () {
		n := (i128(1) << 64) + 2
		println([]int{len: n})
	})
	check('in range', fn () {
		a := [1, 2, 3]
		f := [1, 2, 3]!
		i := i128(2)
		u := u128(1)
		println('${a[i]} ${f[u]} ${a[u..i]} ${'abc'[i].ascii_str()} ${a#[i128(-2)..]}')
		println([]int{len: i, init: 4})
	})
}
