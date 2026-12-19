// A variable, a field or an element returned where a reference is expected is
// returned by its address, and a local variable as a copy.
// { dg-do run }
// { dg-output-file "returned-place-1.out" }

struct Spec {
mut:
	arch string
}

struct Module {
mut:
	specs []Spec
	one   Spec
	fix   [2]Spec
}

const fixed = Spec{'constant'}

fn (m &Module) elem(i int) ?&Spec {
	if i >= m.specs.len {
		return none
	}
	return m.specs[i]
}

fn (mut m Module) mut_elem(i int) &Spec {
	return m.specs[i]
}

fn (m &Module) field() &Spec {
	return m.one
}

fn (m &Module) result() !&Spec {
	return m.fix[1]
}

fn (m &Module) several() (&Spec, int) {
	return m.one, 1
}

fn local(p Spec, which bool) &Spec {
	if which {
		return p
	}
	mut s := Spec{'local'}
	r := &s
	defer {
		unsafe {
			*r = Spec{'changed'}
		}
	}
	return s
}

fn find(a []Spec, name string) ?&Spec {
	for s in a {
		if s.arch == name {
			return s
		}
	}
	return none
}

fn guard(o ?Spec) !&Spec {
	if s := o {
		return s
	}
	return error('none')
}

fn constant() &Spec {
	return fixed
}

fn number() &int {
	a := 4
	return a
}

@[noinline]
fn overwrite(n int) int {
	mut a := [64]int{init: index * n}
	mut t := 0
	for x in a {
		t += x & 1
	}
	return t
}

fn main() {
	mut m := &Module{
		specs: [Spec{'a'}, Spec{'b'}]
		one:   Spec{'one'}
	}
	e := m.elem(1) or { panic('none') }
	m.specs[1].arch = 'changed element'
	println(e.arch)
	f := m.mut_elem(0)
	m.specs[0].arch = 'changed first'
	println(f.arch)
	g := m.field()
	h, _ := m.several()
	m.one.arch = 'changed field'
	println('${g.arch}, ${h.arch}')
	r := m.result() or { panic(err) }
	m.fix[1].arch = 'changed fixed'
	println(r.arch)
	a := local(Spec{'parameter'}, true)
	b := local(Spec{''}, false)
	c := find(m.specs, 'changed first') or { panic('none') }
	d := guard(Spec{'guard'}) or { panic(err) }
	n := number()
	overwrite(3)
	println('${a.arch}, ${b.arch}, ${c.arch}, ${d.arch}, ${constant().arch}, ${*n}')
	println(m.elem(7) == none)
}
