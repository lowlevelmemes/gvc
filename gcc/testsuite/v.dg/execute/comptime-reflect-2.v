// Reflection over the variants of a field's sum type, the fields of a
// field's struct type and of an interface, and in a generic function over
// a type argument that has no fields; a variant names its type in `is`.
module main

type Num = int | string

struct Inner {
	y int
	z string
}

struct Outer {
	a Num
	b Inner
}

interface Named {
	name string
}

struct Person {
	name string
	age  int
}

fn fields_of[T](v T) {
	mut n := 0
	$for f in T.fields {
		n++
	}
	println('${T.name} has ${n} fields')
}

fn describe[T](obj T) {
	$for field in T.fields {
		value := obj.$(field.name)
		$if value is $sumtype {
			$for variant in value.variants {
				if value is variant {
					$if value is $int {
						println('${field.name}: int ${value}')
					} $else $if value is $string {
						println('${field.name}: string ${value}')
					}
				}
			}
		}
	}
}

fn main() {
	$for f in Outer.fields {
		$if f.typ is $sumtype {
			$for v in f.variants {
				println('${f.name} variant ${typeof(v.typ).name}')
			}
		} $else $if f.typ is Inner {
			$for g in f.fields {
				println('${f.name} field ${g.name}')
			}
		}
	}
	p := Named(Person{'ann', 3})
	$for f in Named.fields {
		x := p.$(f.name)
		println('${f.name} = ${x}')
	}
	fields_of(1)
	fields_of(Inner{})
	describe(Outer{
		a: Num(7)
	})
	describe(Outer{
		a: Num('seven')
	})
}

// { dg-do run }
// { dg-output-file "comptime-reflect-2.out" }
