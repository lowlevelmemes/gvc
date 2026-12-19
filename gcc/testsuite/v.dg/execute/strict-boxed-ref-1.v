// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// The official compiler has the str() of what a condition or a cast takes out of
// an interface that was made of a reference give that of the reference.

interface Named {
	name() string
}

interface Any {}

interface Shower {
	str() string
}

struct Custom {
	label string
}

fn (c Custom) name() string {
	return c.label
}

fn (c Custom) str() string {
	return 'custom(${c.label})'
}

struct Record {
	label string
}

fn (r &Record) str() string {
	return 'record(${r.label})'
}

fn through(item &Named) string {
	return match item {
		Custom { item.str() }
		else { '' }
	}
}

fn main() {
	items := [Named(&Custom{'pointer'}), Named(Custom{'value'})]
	for item in items {
		println(through(&item))
		if item is Custom {
			println(item.str())
			println('${item}')
		}
	}
	println(items[0] == Named(Custom{'pointer'}))
	println(items[0] == items[1])
	anys := [Any(&Record{'pointer'}), Any(Record{'value'})]
	for a in anys {
		println((a as Record).str())
		println(a is Record)
		if a is Named {
			println('wrong')
		}
		if a is Record {
			println((a as Shower).str())
		}
	}
}

// { dg-output-file "strict-boxed-ref-1.out" }
