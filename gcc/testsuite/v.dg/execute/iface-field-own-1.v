// { dg-do run }
// { dg-output-file "iface-field-own-1.out" }
// A field of an interface is the struct's own one, also where a struct embedded
// in it has one of the name, which may be immutable.

interface View {
mut:
	content []string
}

struct Cfg {
	content []string
	id      int
}

struct Box {
	Cfg
mut:
	content []string
}

struct Text {
	Cfg
}

interface Reads {
	content []string
}

fn main() {
	mut b := Box{
		Cfg:     Cfg{['cfg'], 1}
		content: ['box']
	}
	mut v := View(b)
	v.content << 'more'
	println(v.content)
	println(b.Cfg.content)
	println(Reads(Text{Cfg{['text'], 2}}).content)
}
