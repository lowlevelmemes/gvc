// What another module keeps private implements no interface of this one at run
// time either, but a value keeps what its own interface has.
// { dg-do run }
// { dg-output-file "iface-private-1.out" }

import os

interface Any {}

interface Setter {
mut:
	set_eof(x bool)
}

interface Closer {
mut:
	close()
}

interface Opened {
	is_opened bool
}

interface AtEof {
	at_eof bool
}

struct Mine {
	n int
}

fn (m Mine) secret() int {
	return m.n
}

interface Secret {
	secret() int
}

struct Wrap {
	os.File
}

fn main() {
	mut f := os.stdout()
	mut a := Any(f)
	println(a is Setter)
	println(a is Closer)
	println(a is Opened)
	println(a is AtEof)
	b := Any(Mine{7})
	println(b is Secret)
	c := b as Secret
	println(c.secret())
	d := Any(Wrap{})
	println(d is Setter)
	println(d is AtEof)
	println(d is Opened)
	match a {
		Setter { println('setter') }
		Closer { println('closer') }
		else { println('else') }
	}
	a = f
}
