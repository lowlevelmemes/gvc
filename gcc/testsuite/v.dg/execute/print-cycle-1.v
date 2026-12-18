// Printing stops at an interface whose object, or an optional reference
// whose value, is already being printed, as the official compiler does.
interface Named {
	name() string
}

struct S {
mut:
	n    int
	peer Named = Empty{}
}

struct Empty {}

fn (e Empty) name() string {
	return 'e'
}

fn (s &S) name() string {
	return 's'
}

interface ITeste {
mut:
	teste ?&ITeste
}

struct Teste {
pub mut:
	teste ?&ITeste
}

fn show(t Teste) {
	println(t)
}

fn main() {
	mut s := &S{
		n: 1
	}
	s.peer = s
	println(s)
	mut a := []Named{}
	a << s
	println(a)
	mut t := Teste{}
	t.teste = &t
	show(t)
}

// { dg-do run }
// { dg-output-file "print-cycle-1.out" }
