// A match on a value that a smart cast narrows to another type than a sum
// or an interface tests the value itself again, and on a sum narrowed to
// an interface, tests of the sum's variants test its tag, as with the
// official compiler.
module main

interface Animal {
	name() string
}

struct Dog {
	n string
}

fn (d Dog) name() string {
	return d.n
}

struct Cat {}

fn (c Cat) name() string {
	return 'cat'
}

fn retest(a Animal) string {
	if a is Dog {
		return match a {
			Dog { 'dog ${a.n}' }
			else { 'other' }
		}
	}
	return 'not a dog'
}

interface Named {
	name() string
}

interface Ident {
	id() int
}

struct Both {}

fn (b Both) name() string {
	return 'both'
}

fn (b Both) id() int {
	return 7
}

type Value = Ident | Named | int

fn tags(v Value) string {
	if v is Named {
		// Both implements Ident, but the sum holds a Named.
		mut s := if v is Ident { 'ident' } else { 'named' }
		s += match v {
			Ident { ' ident' }
			else { ' ${v.name()}' }
		}
		return s
	}
	return 'other'
}

fn main() {
	println(retest(Dog{'rex'}))
	println(retest(Cat{}))
	println(tags(Value(Named(Both{}))))
	println(tags(Value(Ident(Both{}))))
	println(tags(Value(3)))
}

// { dg-do run }
// { dg-output "dog rex(\r\n|\n|\r)not a dog(\r\n|\n|\r)named both(\r\n|\n|\r)other(\r\n|\n|\r)other" }
