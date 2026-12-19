// What does not narrow: a branch that only leaves a loop, and conditions
// stored in what may change or that read what may.
// { dg-do compile }

struct P1 {
	n int
}

struct Q1 {
	s string
}

type Ty = P1 | Q1

struct Holder {
	t Ty
}

fn loops(ts []Ty) int {
	mut n := 0
	for t in ts {
		if t !is P1 {
			continue
		}
		n += t.n // { dg-error "type 'Ty' has no field 'n'" }
	}
	for t in ts {
		if t !is P1 || n == 3 {
			break
		}
		n += t.n // { dg-error "type 'Ty' has no field 'n'" }
	}
	return n
}

fn changing(t Ty) int {
	mut p := t is P1
	if p {
		return t.n // { dg-error "type 'Ty' has no field 'n'" }
	}
	p = false
	return 0
}

fn reads_mut() int {
	mut t := Ty(P1{4})
	p := t is P1
	t = Q1{'x'}
	if p {
		return t.n // { dg-error "type 'Ty' has no field 'n'" }
	}
	return 0
}

fn reads_ref(x &Holder) int {
	p := x.t is P1
	if p {
		return x.t.n // { dg-error "type 'Ty' has no field 'n'" }
	}
	return 0
}

fn negated(t Ty) int {
	p := t is P1
	if !p {
		return 0
	}
	return t.n // { dg-error "type 'Ty' has no field 'n'" }
}

fn main() {
	println(loops([Ty(P1{4})]))
	println(changing(P1{4}))
	println(reads_mut())
	println(reads_ref(&Holder{P1{4}}))
	println(negated(P1{4}))
}
