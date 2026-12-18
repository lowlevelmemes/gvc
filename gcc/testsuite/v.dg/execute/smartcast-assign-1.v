// Assigning to what a smart cast narrows replaces the whole value, as with
// the official compiler.
interface Ctx {}

struct Val {
	inner Ctx
}

struct Bg {}

type Sum = Bg | Val2

struct Val2 {
	next []Sum
}

fn depth(c Ctx) int {
	mut cur := c
	mut n := 0
	for {
		match cur {
			Val {
				cur = cur.inner
				n++
			}
			else {
				return n
			}
		}
	}
	return n
}

fn sdepth(s Sum) int {
	mut cur := s
	mut n := 0
	for {
		if mut cur is Val2 {
			cur = cur.next[0]
			n++
		} else {
			break
		}
	}
	return n
}

fn main() {
	println(depth(Ctx(Val{Val{Bg{}}})))
	println(sdepth(Sum(Val2{[Sum(Val2{[Sum(Bg{})]})]})))
}

// { dg-do run }
// { dg-output-file "smartcast-assign-1.out" }
