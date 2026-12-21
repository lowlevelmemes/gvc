// The closures that something may still call when their block ends are
// kept: those that a copy, a method, a function, a field read or a local
// takes from a local (a literal or what a call gave), those stored in an array that another one shares, and
// those of a function that also keeps them.  New closures, which take the
// thunks of released ones, do not change what they call.
// { dg-do run }
// { dg-output-file "closure-free-4.out" }

struct Cb {
mut:
	f fn () int = zero
}

struct Holder {
mut:
	fns  []fn () int
	recs []fn (mut Holder)
}

struct Wrap {
mut:
	list []fn () int
}

fn zero() int {
	return 0
}

fn (c Cb) give(mut h Holder) {
	h.fns << c.f
}

fn store(fs []fn () int, mut h Holder) {
	h.fns << fs[0]
}

fn store_map(m map[string]fn () int, mut h Holder) {
	h.fns << m['k']
}

fn make_cb() Cb {
	return Cb{}
}

fn from_call(n int, mut h Holder) {
	mut s := make_cb()
	s.f = fn [n] () int {
		return n
	}
	t := s
	h.fns << t.f
}

fn copied(n int) fn () int {
	s := Cb{
		f: fn [n] () int {
			return n
		}
	}
	t := s
	return t.f
}

fn read(n int) fn () int {
	s := Cb{
		f: fn [n] () int {
			return n
		}
	}
	return s.f
}

fn by_method(n int, mut h Holder) {
	s := Cb{
		f: fn [n] () int {
			return n
		}
	}
	s.give(mut h)
}

fn by_function(n int, mut h Holder) {
	fs := [fn [n] () int {
		return n
	}]
	store(fs, mut h)
	m := {
		'k': fn [n] () int {
			return n + 1
		}
	}
	store_map(m, mut h)
}

fn by_or(n int, mut h Holder) {
	m := {
		'k': fn [n] () int {
			return n
		}
	}
	f := m['k'] or { zero }
	h.fns << f
}

fn by_alias(n int, mut h Holder) {
	s := Cb{
		f: fn [n] () int {
			return n
		}
	}
	g := s.f
	g()
	h.fns << g
}

fn reassigned_alias(n int, mut h Holder) {
	mut f := fn [n] () int {
		return n
	}
	g := f
	f = fn [n] () int {
		return n + 1
	}
	h.fns << fn [g] () int {
		return g()
	}
	f()
}

fn shared_array(n int, mut d []fn () int, a []fn () int) {
	mut w := Wrap{
		list: []fn () int{}
	}
	w.list = a
	w.list << fn [n] () int {
		return n
	}
	d[1]()
}

fn self_capture(n int, mut h Holder) {
	mut f := fn [n] (mut h Holder) {}
	f = fn [n, f] (mut h Holder) {
		h.recs << f
	}
	f(mut h)
}

fn leaky(n int, mut h Holder) fn () int {
	f := fn [n] () int {
		return n
	}
	h.fns << f
	return f
}

fn churn() int {
	mut s := 0
	for i in 0 .. 5000 {
		f := fn [i] () int {
			return i
		}
		s += f()
	}
	return s
}

fn main() {
	mut h := Holder{}
	a := copied(11)
	b := read(12)
	by_method(13, mut h)
	by_function(14, mut h)
	by_or(16, mut h)
	by_alias(17, mut h)
	reassigned_alias(18, mut h)
	mut base := []fn () int{len: 1, cap: 4, init: zero}
	mut d := base.clone()
	d = unsafe { base }
	d << zero
	shared_array(19, mut d, base)
	self_capture(20, mut h)
	_ = leaky(21, mut h)
	c := leaky(22, mut h)
	from_call(23, mut h)
	println(churn())
	println('${a()} ${b()}')
	for f in h.fns {
		print('${f()} ')
	}
	println('')
	println(d[1]())
	println(h.recs.len)
	h.recs[0](mut h)
	println(h.recs.len)
	println(c())
}
