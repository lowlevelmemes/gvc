// { dg-do compile }
// What a rlock block locks is only read, as other threads may read it too.

struct Va {
mut:
	n int
	a []int
	m map[string]int
}

fn (mut v Va) inc() {
	v.n++
}

struct Wrap {
mut:
	s shared Va
}

fn set(mut v Va) {
	v.n = 2
}

fn main() {
	shared s := Va{}
	shared l := [2, 1]
	shared m := map[string]int{}
	mut w := Wrap{}
	rlock s, l, m {
		s.n = 1 // { dg-error "'s' has an 'rlock' but needs a 'lock'" }
		s.n++ // { dg-error "'s' has an 'rlock' but needs a 'lock'" }
		s.a << 1 // { dg-error "'s' has an 'rlock' but needs a 'lock'" }
		s.m['a'] = 1 // { dg-error "'s' has an 'rlock' but needs a 'lock'" }
		s.inc() // { dg-error "'s' has an 'rlock' but needs a 'lock'" }
		set(mut s) // { dg-error "immutable" }
		l << 3 // { dg-error "'l' has an 'rlock' but needs a 'lock'" }
		l[0] = 4 // { dg-error "'l' has an 'rlock' but needs a 'lock'" }
		l[0]++ // { dg-error "'l' has an 'rlock' but needs a 'lock'" }
		l.sort() // { dg-error "immutable" }
		l.insert(0, 1) // { dg-error "immutable" }
		for mut x in l { // { dg-error "immutable" }
			x = 1
		}
		m['a'] = 1 // { dg-error "'m' has an 'rlock' but needs a 'lock'" }
		m['a']++ // { dg-error "'m' has an 'rlock' but needs a 'lock'" }
		m.delete('a') // { dg-error "immutable" }
		mut r := &s // { dg-error "cannot have a mutable reference to it" }
		r.n = 5
		unsafe {
			s.n = 6 // { dg-error "'s' has an 'rlock' but needs a 'lock'" }
		}
		println(s.n + l[0] + m['a'] + l.len)
	}
	rlock w.s {
		w.s.n = 1 // { dg-error "'w.s' has an 'rlock' but needs a 'lock'" }
	}
	lock s, l, m {
		s.n = 1
		s.inc()
		l << 3
		m['a']++
	}
}
