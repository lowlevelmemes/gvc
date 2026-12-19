// With -fv-issue-compatible, typeof, casts to sums and type arguments leave
// out the alias of arithmetic, which prints as its left operand does, and a
// u64 is divided by an i64 as a signed integer.
// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-alias-arith-1.out" }
import time

type Meters = int
type Big = i64
type Ratio = f64
type Tiny = i8
type Value = Meters | int | string

struct Holder {
	m Meters
}

fn (m Meters) str() string {
	return '${int(m)}m'
}

fn name[T](a T) string {
	return T.name
}

fn now() u64 {
	return 5_000_000
}

fn main() {
	a := Meters(7)
	b := Meters(2)
	g := Big(8)
	r := Ratio(1.5)
	h := Holder{
		m: 11
	}
	println('${typeof(a + b).name} ${typeof(a * 2).name} ${typeof(g * g).name} ${typeof(r * 2).name}')
	println('${typeof(-a).name} ${typeof((a)).name} ${typeof(a << 1).name} ${typeof(a).name}')
	println(name(a + b))
	println(name(-a))
	println(Value(a + b))
	println(a * 2)
	println('${a * 2} ${2 * a} ${h.m * 2} ${a + g}')
	println((now() - u64(1_000_000)) / time.millisecond)
	println(time.millisecond * now())
	last := time.millisecond - now()
	println(last)
	u := u64(10)
	i := i64(-3)
	n := int(-3)
	println('${u / i} ${u % i} ${u / u64(3)} ${u32(7) / n}')
	t := Tiny(-7)
	w := u16(7)
	println('${t / w} ${t * w}')
}
