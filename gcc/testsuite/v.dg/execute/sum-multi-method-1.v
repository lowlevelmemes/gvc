// In a match branch of several variants of a sum, a method that each of
// them has is that of the variant held, as with the official compiler,
// rather than one of the sum, also one promoted from an embedded struct.
struct Common {
	id int
}

fn (c Common) name() string {
	return 'common ${c.id}'
}

struct Aa {
	Common
}

struct Bb {
	id int
}

fn (b Bb) name() string {
	return 'bb ${b.id}'
}

struct Cc {}

type Item = Aa | Bb | Cc

fn (i Item) name() string {
	mut s := ''
	match i {
		Aa, Bb { s = i.name() }
		Cc { s = 'cc' }
	}
	return s
}

fn main() {
	println(Item(Aa{Common{1}}).name())
	println(Item(Bb{2}).name())
	println(Item(Cc{}).name())
}

// { dg-do run }
// { dg-output "common 1(\r\n|\n|\r)bb 2(\r\n|\n|\r)cc" }
