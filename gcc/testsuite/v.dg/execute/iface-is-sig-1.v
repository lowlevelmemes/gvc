// { dg-do run }
// A type test or a cast against another interface compares the signatures of
// the methods and the types of the fields of what the interface holds, not
// their names alone.

interface Any {}

interface HasX {
	x int
}

interface HasText {
	x string
}

interface Namer {
	name() string
}

interface Counter {
	name() int
}

interface Adder {
	add(n int) int
}

interface Adder2 {
	add(n int, m int) int
}

interface AdderF {
	add(n f64) int
}

interface Runner {
	run(f fn (int) string) string
}

interface Runner2 {
	run(f fn (string) string) string
}

interface Opt {
	opt() ?int
}

interface Res {
	opt() !int
}

interface Shower {
	show(n Namer) string
}

struct S {
	x string = 'abc'
}

fn (s S) name() int {
	return 7
}

fn (s S) add(n int) int {
	return n + 1
}

fn (s S) run(f fn (int) string) string {
	return f(4)
}

fn (s S) opt() ?int {
	return 3
}

fn (s S) show(n Namer) string {
	return 'shows ' + n.name()
}

struct Named {}

fn (n Named) name() string {
	return 'named'
}

fn main() {
	a := Any(S{})
	println([a is HasX, a is HasText, a is Namer, a is Counter])
	println([a is Adder, a is Adder2, a is AdderF])
	println([a is Runner, a is Runner2, a is Opt, a is Res, a is Shower])
	if a is HasText {
		println(a.x)
	}
	if a is Counter {
		println(a.name())
	}
	if a is Runner {
		println(a.run(fn (n int) string {
			return 'n${n}'
		}))
	}
	if a is Shower {
		println(a.show(Named{}))
	}
	match a {
		HasX { println('wrong') }
		Namer { println('wrong') }
		Adder { println(a.add(1)) }
		else { println('else') }
	}
	println((a as Adder).add(2))
}

// { dg-output-file "iface-is-sig-1.out" }
