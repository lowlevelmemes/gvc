// The official compiler takes the names of the declaration only.
// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-escaped-from-1.out" }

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
