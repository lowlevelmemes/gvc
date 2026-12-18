// { dg-do run }
// { dg-output-file "iface-alias-box-1.out" }

interface Val {}

struct Null {}

struct Other {}

type NullAlias = Null

type IntAlias = int

fn show(v Val) {
	println(v)
}

fn unwrap(v Val) Null {
	match v {
		Null {
			return v
		}
		else {
			panic('expected Null')
		}
	}
}

fn main() {
	// A struct literal of an alias is one of the struct.
	println(typeof(NullAlias{}).name)
	a := Val(NullAlias{})
	println(a)
	// A variable of the alias is held as such.
	y := NullAlias{}
	println(typeof(y).name)
	show(y)
	b := Val(y)
	println(b)
	show(IntAlias(4))
	// `is`, `as` and `match` take the alias for the type, and the
	// other way round.
	println(a is Null)
	println(a is NullAlias)
	println(b is Null)
	println(b is NullAlias)
	c := Val(Null{})
	println(c is NullAlias)
	println(c as NullAlias)
	println(b as Null)
	println(unwrap(y))
	println(unwrap(c))
	d := Val(Other{})
	println(d is Null)
	println(d is NullAlias)
	mut arr := []Val{}
	arr << NullAlias{}
	arr << y
	println(arr)
}
