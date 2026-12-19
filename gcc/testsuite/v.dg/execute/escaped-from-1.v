// The names that str() gives, and those of the declaration, make enum values.
// { dg-do run }
// { dg-output-file "escaped-from-1.out" }

enum Kind {
	@type
	b
	mut
}

fn main() {
	for name in ['type', '@type', 'b', '@b', 'mut', '@mut'] {
		println(Kind.from(name) or {
			println('no ${name}')
			Kind.b
		})
	}
	println(Kind.from(Kind.@type.str()) or { Kind.b })
}
