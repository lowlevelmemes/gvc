// As with the official compiler, a narrowed value given a value of the
// variant it is narrowed to stays narrowed and one given anything else
// does not, from there to the end of the statement that the assignment is
// in, but for the other branches of that statement; replacing what holds
// a narrowed field ends its narrowing; and a narrowed value passed where
// its declared type is expected is passed whole.
type Val = int | string

struct Box {
mut:
	v Val
}

type Item = Box | int

fn kind(v Val) string {
	return match v {
		int { 'int' }
		string { 'string' }
	}
}

fn branches(c bool) string {
	mut x := Val(1)
	mut s := ''
	if mut x is int {
		if c {
			x = 'changed'
			s = kind(x)
		} else {
			s = 'kept ${x + 1}'
		}
		s += ' ' + kind(x)
	}
	return s
}

fn main() {
	mut x := Val(1)
	if mut x is int {
		x = 7
		println(x + 1)
		x = 'str'
		println(x)
	}
	println(branches(true))
	println(branches(false))
	mut it := Item(Box{
		v: Val(1)
	})
	if mut it is Box {
		if mut it.v is int {
			it = Box{
				v: Val('s')
			}
			println(it.v)
		}
	}
}

// { dg-do run }
// { dg-output "8(\r\n|\n|\r)Val\\('str'\\)(\r\n|\n|\r)string string(\r\n|\n|\r)kept 2 int(\r\n|\n|\r)Val\\('s'\\)" }
