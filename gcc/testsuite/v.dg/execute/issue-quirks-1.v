// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-quirks-1.out" }
// What the official compiler does against its documentation, or in one
// place but not in another.

import strings
import time

struct Counter {
mut:
	n int
}

fn (mut c Counter) up() int {
	c.n++
	return c.n
}

union Defaults {
	b u8
	a int = 5
	c u16 = 9
}

type Value = f64 | int | string

type Held = Counter | []time.Time | int | time.Time

interface Any {}

type Num = int | string

type NumAlias = Num

fn made[T](a int, b int) T {
	return T{a, b}
}

fn is_ref[T](x T) string {
	a := $if T !is &V { 'not' } $else { 'ref' }
	b := $if !(T is &V) { 'not' } $else { 'ref' }
	return a + ' ' + b
}

fn cut(c bool, n int) Value {
	return Value(if c { n } else { 2.5 })
}

fn main() {
	// Formats of other bases lose the base with a sign.
	println('${u8(42):+x} ${42:+08X} ${42:+o} ${i64(-42):+b}')
	// Guards take no negative index.
	a := [1, 2, 3]
	if x := a#[-1] {
		println(x)
	} else {
		println('no')
	}
	println(a#[-1])
	// The elements of T{a, b} are dropped for arrays.
	println(made[[]int](1, 2))
	println(made[[2]int](1, 2))
	// Patterns of references that are negated.
	one := 1
	println(is_ref(one))
	println(is_ref(&one))
	// Types without a name.
	println(typeof(typeof[?int]().payload_type).name)
	println(typeof(typeof[[]int]().element_type).name)
	println(Held(time.Time{}).type_name())
	println(Held([time.Time{}]).type_name())
	println(Any([time.Time{}]).type_name())
	println(Any(Counter{}).type_name())
	// Division without a sign.
	c := u32(7)
	d := -2
	println('${c / d} ${d / c} ${c % d} ${d % c} ${u8(7) / d}')
	// The defaults of unions.
	println(unsafe { Defaults{ b: 7 }.a })
	println(unsafe { Defaults{ c: 7 }.a })
	// Floats cut to integers.
	println(cut(true, 1))
	println(cut(false, 1))
	// Methods bound to elements.
	mut counters := [Counter{1}]
	f := counters[0].up
	println(f())
	println(f())
	println(counters[0].n)
	mut named := {
		'a': Counter{4}
	}
	g := named['a'].up
	println(g())
	println(named['a'].n)
	// Zeros that references to aliases of sums refer to.
	z := &NumAlias(Num(int(0)))
	if z is int {
		println(z)
	}
	// Bytes taken for runes.
	mut b := strings.new_builder(10)
	b.indent('{é "é"}')
	println(b.str().bytes())
}
