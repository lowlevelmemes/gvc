// { dg-do run }
// { dg-options "-O2 -mavx2" { target i?86-*-* x86_64-*-* } }
// { dg-require-effective-target avx2_runtime { target i?86-*-* x86_64-*-* } }
// { dg-output-file "aligned-elements-1.out" }
// The elements of arrays, the arguments of threads and what closures capture
// are not aligned as @[aligned] asks, and no code relies on it.  Variables and
// objects of their own are.

@[aligned: 64]
struct Vec {
mut:
	a [8]f64
}

struct Both {
mut:
	k u8
	v Vec
}

fn vec(n int) Vec {
	return Vec{
		a: [8]f64{init: f64(n + index)}
	}
}

fn aligned(v &Vec) bool {
	return u64(voidptr(v)) % 64 == 0
}

fn (mut x Vec) add(y &Vec) {
	for i in 0 .. 8 {
		x.a[i] += y.a[i] * y.a[7 - i]
	}
}

fn work(k u8, x Vec) f64 {
	mut y := x
	y.add(&x)
	return y.a[3] + k
}

fn keep(v Vec) &Vec {
	return &v
}

fn main() {
	mut t := 0.0
	for n in 1 .. 20 {
		mut a := []Vec{len: n, init: vec(index)}
		mut b := []Both{len: n, init: Both{1, vec(index)}}
		y := vec(2)
		for mut x in a {
			x.add(&y)
		}
		for mut x in b {
			x.v.add(&y)
		}
		mut z := a[n - 1]
		f := fn [n, mut z] () f64 {
			z.add(&z)
			return z.a[n % 8]
		}
		h := spawn work(u8(n), z)
		t += a[n / 2].a[3] + b[n - 1].v.a[1] + f() + h.wait()
	}
	println(t)
	println(sizeof(Both))
	println(__offsetof(Both, v))
	mut local := Both{}
	boxed := &Both{}
	println(aligned(&local.v))
	println(aligned(&boxed.v))
	println(aligned(keep(vec(1))))
}
