// The closures that the official compiler releases when they are no longer
// used are released: those in the fields, elements and map values of a
// local, also one that a call gave, those a local of a function type is given
// anew or that a local only calls, those called where they are made, dropped, or called by a thread.
// Each part makes closures without end; the heap stays small after each.
// { dg-do run }
// { dg-output-file "closure-free-3.out" }

struct Cb {
mut:
	f fn () int = zero
	n int
}

struct Wrap {
mut:
	list []fn () int
	by   map[string]fn () int
}

struct Big {
	data []int
}

fn (b Big) second() int {
	return b.data[1]
}

fn zero() int {
	return 0
}

fn make_cb() Cb {
	return Cb{}
}

fn make_fn(a []int) fn () int {
	return fn [a] () int {
		return a[2]
	}
}

fn make_kept(a []int) fn () int {
	f := fn [a] () int {
		return a[3]
	}
	return f
}

fn small() bool {
	gc_collect()
	return gc_heap_usage().heap_size < 16 * 1024 * 1024
}

fn data(round int) []int {
	return []int{len: 64, init: round + index}
}

fn main() {
	rounds := 100000
	mut keep := i64(0)
	for round in 0 .. rounds {
		a := data(round)
		s := Cb{
			f: fn [a] () int {
				return a[1]
			}
		}
		keep += s.f() + s.n
	}
	println('struct literal ${small()}')
	for round in 0 .. rounds {
		a := data(round)
		mut s := Cb{}
		s.f = fn [a] () int {
			return a[1]
		}
		s.n++
		keep += s.f() + s.n
	}
	println('field ${small()}')
	for round in 0 .. rounds {
		a := data(round)
		fs := [fn [a] () int {
			return a[1]
		}, fn [a] () int {
			return a[2]
		}]
		keep += fs[0]() + fs[1]() + fs.len
	}
	println('array literal ${small()}')
	for round in 0 .. rounds {
		a := data(round)
		mut fs := []fn () int{}
		fs << fn [a] () int {
			return a[1]
		}
		fs << [fn [a] () int {
			return a[2]
		}]
		mut w := Wrap{}
		w.list << fn [a] () int {
			return a[3]
		}
		keep += fs[0]() + fs[1]() + w.list[0]()
	}
	println('appended ${small()}')
	for round in 0 .. rounds {
		a := data(round)
		m := {
			'x': fn [a] () int {
				return a[1]
			}
		}
		mut n := map[string]fn () int{}
		n['y'] = fn [a] () int {
			return a[2]
		}
		mut w := Wrap{}
		w.by['z'] = fn [a] () int {
			return a[3]
		}
		keep += m['x']() + n['y']() + w.by['z']()
	}
	println('map ${small()}')
	for round in 0 .. rounds {
		a := data(round)
		s := Cb{
			f: fn [a] () int {
				return a[1]
			}
		}
		g := s.f
		f := fn [a] () int {
			return a[2]
		}
		h := f
		keep += g() + h()
	}
	println('alias ${small()}')
	for round in 0 .. rounds / 4 {
		a := data(round)
		mut f := fn [a] () int {
			return a[1]
		}
		for j in 0 .. 4 {
			f = fn [a, j] () int {
				return a[j]
			}
			keep += f()
		}
		keep += f()
	}
	println('assigned ${small()}')
	for round in 0 .. rounds {
		a := data(round)
		f := if round % 2 == 0 {
			fn [a] () int {
				return a[1]
			}
		} else {
			fn [a] () int {
				return a[2]
			}
		}
		b := Big{
			data: a
		}
		g := b.second
		keep += f() + g()
	}
	println('if and method ${small()}')
	for round in 0 .. rounds {
		a := data(round)
		mut s := make_cb()
		s.f = fn [a] () int {
			return a[1]
		}
		keep += s.f()
	}
	println('from a call ${small()}')
	for round in 0 .. rounds {
		a := data(round)
		keep += fn [a] () int {
			return a[1]
		}()
		_ = fn [a] () int {
			return a[2]
		}
		keep += make_fn(a)()
		_ = make_fn(a)
		f := make_fn(a)
		g := make_kept(a)
		keep += f() + g()
	}
	println('called and dropped ${small()}')
	for round in 0 .. 3000 {
		a := []int{len: 4096, init: round}
		t := spawn fn [a] () int {
			return a[1]
		}()
		keep += t.wait()
	}
	println('thread ${small()}')
	println(keep)
}
