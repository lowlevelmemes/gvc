// Closures that leave their block are kept, and those that are released give
// their thunks to new ones, whichever way their block ends.
// { dg-do run }
// { dg-output-file "closure-free-2.out" }

struct Holder {
mut:
	fns []fn () int
}

fn make(n int) fn () int {
	f := fn [n] () int {
		return n * 2
	}
	return f
}

fn apply(f fn () int) int {
	return f()
}

fn early(n int) int {
	f := fn [n] () int {
		return n + 1
	}
	if n > 5 {
		return f()
	}
	mut s := 0
	for i in 0 .. 10 {
		g := fn [i] () int {
			return i
		}
		if g() == 1 {
			continue
		}
		if g() == 4 {
			break
		}
		s += g()
	}
	return f() * 100 + s
}

fn recovers(n int) int {
	defer {
		if _ := recover() {
		}
	}
	f := fn [n] () int {
		if n == 3 {
			panic('three')
		}
		return n
	}
	return f()
}

fn main() {
	mut h := Holder{}
	{
		// From the first region of thunks, released once others exist.
		seven := 7
		old := fn [seven] () int {
			return seven
		}
		for i in 0 .. 3000 {
			g := fn [i] () int {
				return i
			}
			h.fns << g
		}
		assert old() == 7
	}
	eight := 8
	reuse := fn [eight] () int {
		return eight
	}
	assert reuse() == 8
	mut sum := 0
	for i in 0 .. 100000 {
		f := fn [i] () int {
			return i % 7
		}
		sum += f()
	}
	m := make(21)
	x := 5
	k := fn [x] () int {
		return x
	}
	inner := fn [k] () int {
		return k() + 1
	}
	t := spawn k()
	v := if sum > 0 {
		y := 3
		f := fn [y] () int {
			return y * 3
		}
		f()
	} else {
		0
	}
	for i in 0 .. 1000 {
		f := fn [i] () int {
			return i
		}
		assert f() == i
	}
	for i, f in h.fns {
		assert f() == i
	}
	assert m() == 42
	assert apply(k) == 5
	assert inner() == 6
	assert t.wait() == 5
	println(sum)
	println(v)
	println(early(2))
	println(early(7))
	println(recovers(3))
	println(recovers(2))
	println('ok')
}
