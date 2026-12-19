// Branches that give a value of the declared type of a narrowed variable end
// the narrowing.
// { dg-do run }
// { dg-output-file "narrowed-assign-3.out" }

struct Leaf {
	n int
}

struct Link {
	base &Ty
}

type Ty = Leaf | Link

fn copy_of(t &Ty) Ty {
	return *t
}

fn follow(t Ty) Ty {
	mut c := t
	for _ in 0 .. 8 {
		if c is Link {
			base := *c.base
			p := copy_of(base)
			c = if p is Leaf { copy_of(base) } else { base }
			continue
		}
		break
	}
	return c
}

fn replace(t Ty, u Ty) Ty {
	mut e := t
	if e is Leaf {
		e = match u {
			Leaf { copy_of(t) }
			else { u }
		}
	}
	return e
}

fn keep(t Ty) int {
	mut e := t
	if mut e is Leaf {
		e = if e.n > 3 { Leaf{1} } else { Leaf{2} }
		return e.n
	}
	return 0
}

fn main() {
	a := Ty(Leaf{4})
	b := Ty(Link{&a})
	println(follow(Ty(Link{&b})))
	println(replace(a, a))
	println(replace(a, b) is Link)
	println(keep(a))
	println(keep(Leaf{2}))
}
