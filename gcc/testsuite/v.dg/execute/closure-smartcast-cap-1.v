// As with the official compiler, a closure captures a variable that a
// smart cast narrows as it narrows it.
module main

struct Aa {
	a int
}

struct Bb {
	b int
}

type Type = Aa | Bb

fn main() {
	t := Type(Aa{
		a: 2
	})
	match t {
		Aa {
			f := fn [t] () string {
				return '${typeof(t).name} ${t.a}'
			}
			println(f())
		}
		Bb {}
	}
}

// { dg-do run }
// { dg-output "Aa 2" }
