// { dg-options "-Wno-attributes" }
// The strings of `attrs` keep the quotes and the raw prefixes of strings
// as written, and show call-style attributes with all their arguments,
// `name_key` for named ones and `name_N` for the later positional ones,
// as do the attributes that reflection loops give.

@[attribute]
struct Route {
	path string
	n    int
}

struct Fields {
	f int @['plain'; r'raw1'; r"raw2"; k: r'x\ny'; k2: 'q'; k3: "dq"; "it's"]
	g int @[json(name: "u_n"); foo("x"); bar(r'y\n'); baz('z', 3, k: 4, .e); q(.en, 'w')]
	h int @[Route('/a', n: 2); other('x', 'y')]
}

struct Meth {}

@[baz('z', 3, k: 4); r'raw'; 'q'; xx: "d"]
fn (s Meth) m() {}

enum Values {
	a @[baz('z', 3, k: 4); r'raw'; xx: "d"]
}

@[baz('z', 3, k: 4); r'raw'; xx: "d"]
struct Decl {}

fn main() {
	$for f in Fields.fields {
		println(f.attrs)
		$for a in f.attributes {
			println('${a.name}|${a.has_arg}|${a.arg}')
		}
		for a in f.attributes {
			println('rt ${a.name}|${a.has_arg}|${a.arg}')
		}
	}
	$for m in Meth.methods {
		println(m.attrs)
		$if 'xx: "d"' in m.attrs {
			println('in')
		}
		$if m.attrs.len == 6 {
			println('len6')
		}
		println(m.attrs[1])
	}
	$for v in Values.values {
		println(v.attrs)
	}
	$for a in Decl.attributes {
		println('${a.name}|${a.has_arg}|${a.arg}')
	}
}

// { dg-output-file "attr-strings-1.out" }
