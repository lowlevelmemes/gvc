// More of the builtin module that the official one has, as it has it:
// split_once, rsplit_once, trim_indexes, wrap, at_exit, error_sentinel,
// the flags of arrays, and reflection variables as FieldData, EnumData,
// FunctionData and VariantData values; and the generic methods of rand's
// PRNG and os.dev_null.
module main

import os
import rand

struct Point {
	x int @[json: 'X']
mut:
	y    ?string
	tags []string
	next &Point = unsafe { nil }
}

fn (p Point) norm(scale int, name string) f64 {
	return 0
}

enum Colour {
	red   @[json: 'R']
	green = 5
}

type Shape = Point | int

fn find(x int) !int {
	if x < 0 {
		return error_sentinel
	}
	return x
}

fn show(f FieldData) string {
	return '${f.name} pub=${f.is_pub} mut=${f.is_mut} attrs=${f.attrs} option=${f.is_option} array=${f.is_array} ind=${f.indirections} n=${f.attributes.len}'
}

fn main() {
	at_exit(fn () {
		println('at exit 1')
	}) or { println(err) }
	at_exit(fn () {
		println('at exit 2')
	}) or { println(err) }
	for s in ['a=b', 'a=b=c', 'abc', '=', ''] {
		a, b := s.split_once('=') or { 'none', 'none' }
		c, d := s.rsplit_once('=') or { 'none', 'none' }
		println('[${a}|${b}] [${c}|${d}]')
	}
	for s in ['-hi-', '--', '', 'x', ' a b ', '-x'] {
		l, r := s.trim_indexes('- ')
		println('${l} ${r}')
	}
	text := 'Hello, my name is Carl and I am a delivery person with a very_long_word_here ok'
	println(text.wrap(width: 20))
	println(text.wrap(width: 10, end: '|'))
	println('[' + text.wrap(width: 0) + '] [' + ''.wrap() + ']')
	println(find(-1) or { -1 })
	find(-2) or { println('${err.msg()} ${err.code()}') }
	gc_set_warn_proc(gc_get_warn_proc())
	_ = VContext{}
	mut a := []int{cap: 2}
	unsafe { a.flags.set(.nogrow) }
	a << 1
	a << 2
	nogrow := a.flags.has(.nogrow)
	noslices := a.flags.has(.noslices)
	println('${a} ${nogrow} ${noslices}')
	unsafe {
		a.flags.set(.nofree)
		a.free()
	}
	println(a.len)
	b := [1, 2, 3]
	c := b[1..]
	is_slice := c.flags.has(.is_slice)
	println(is_slice)
	$for f in Point.fields {
		println(show(f))
	}
	mut fields := []FieldData{}
	$for f in Point.fields {
		fields << f
	}
	println(fields.map(it.name))
	$for v in Colour.values {
		e := v
		println('${e.name} ${e.value} ${e.attrs} ${e.attributes.len}')
	}
	$for m in Point.methods {
		fd := m
		println('${fd.name} ${fd.args.len} ${fd.attrs}')
		for p in fd.args {
			println(p.name)
		}
	}
	mut nv := 0
	$for v in Shape.variants {
		vd := v
		_ = vd.typ
		nv++
	}
	println(nv)
	mut r := rand.new_default(seed_: [u32(7), 8])
	mut arr := [1, 2, 3, 4, 5, 6]
	r.shuffle(mut arr) or {}
	println(arr)
	println(r.shuffle_clone(arr) or { [] })
	println(r.choose(arr, 3) or { [] })
	println(r.element(arr) or { 0 })
	println(r.sample(arr, 4))
	r.choose(arr, 9) or { println(err) }
	r.element([]int{}) or { println(err) }
	rand.seed([u32(1), 2])
	mut arr2 := [1, 2, 3, 4, 5, 6]
	rand.shuffle(mut arr2) or {}
	println(arr2)
	println(rand.choose(arr2, 2) or { [] })
	println(os.dev_null)
}

// { dg-do run }
// { dg-output-file "builtin-api-3.out" }
