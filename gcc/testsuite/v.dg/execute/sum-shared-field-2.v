// The fields that all the variants of a sum have, through those that are
// sums themselves, are read and written, as are those that the variants
// of a match branch of several share, as V's documentation has it.
module main

type Master = Sub1 | Sub2

struct Sub1 {
mut:
	val  int
	name string
}

struct Sub2 {
mut:
	name string
	val  int
}

struct Sub3 {
mut:
	name string
	val  int
}

type Master2 = Master | Sub3

struct Foo {
mut:
	num int
}

struct Bar {
mut:
	text string
}

struct Baz {
mut:
	text string
}

type FBB = Bar | Baz | Foo

fn main() {
	mut m := Master2(Master(Sub2{
		name: 'two'
		val:  2
	}))
	println('${m.val} ${m.name}')
	m.val += 40
	println(m.val)
	mut arr := [FBB(Foo{22}), Bar{'bar'}, Baz{'baz'}]
	for mut a in arr {
		match mut a {
			Bar, Baz {
				a.text = 'I am ' + a.text
				println(a.text)
			}
			Foo {
				a.num = 11
			}
		}
	}
	println(arr)
}

// { dg-do run }
// { dg-output-file "sum-shared-field-2.out" }
