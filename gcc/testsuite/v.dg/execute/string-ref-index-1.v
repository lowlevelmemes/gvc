// Indexing a `&string` gives one of several strings, as with other pointers.
// { dg-do run }
// { dg-output-file "string-ref-index-1.out" }

struct Probe {
mut:
	vals &string = unsafe { nil }
}

fn (mut p Probe) get(slot int) int {
	unsafe {
		if p.vals[slot].len == 3 {
			return p.vals[slot].len
		}
		p.vals[slot] = 'abcd'
		return p.vals[slot].len + 100
	}
}

fn param(s &string, i int) string {
	return unsafe { s[i] }
}

fn part(s &string) string {
	return s[1..]
}

fn main() {
	mut a := ['abc', 'de']
	mut p := Probe{
		vals: unsafe { &string(a.data) }
	}
	println(p.get(0))
	println(p.get(1))
	println(a)
	println(param(p.vals, 1))
	println(part(p.vals))
	q := p.vals
	println(unsafe { q[1].len })
	s := 'xyz'
	t := &s
	println(unsafe { (*t)[0] })
	println(t[1..])
}
