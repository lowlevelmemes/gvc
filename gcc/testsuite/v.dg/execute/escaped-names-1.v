// The `@` of a name is part of it where it prints and in reflection.
// { dg-do run }
// { dg-output-file "escaped-names-1.out" }

enum Kind {
	@type
	@mut
	b
}

struct Ss {
	@type  int
	@plain int
	type2  int
	inner  struct {
		@match int
	}
}

interface Named {
	@type int
}

struct Gen[T] {
	@type T
}

type Sum = Ss | int

fn (s Ss) @match() int {
	return 1
}

fn (s Ss) names() []string {
	mut out := []string{}
	$for f in Ss.fields {
		$if f.name == '@type' {
			out << 'escaped'
		} $else $if f.name == 'type' {
			out << 'bare'
		}
	}
	return out
}

fn main() {
	s := Ss{}
	println(s)
	println('${s}')
	println([s])
	println(Sum(s))
	println(Named(s))
	println(Gen[int]{})
	println(s.names())
	$for f in Ss.fields {
		$if f.typ is int {
			println(f.name)
			println(s.$(f.name))
		}
	}
	$for m in Ss.methods {
		println('${m.name} ${m.location.len > 0}')
	}
	$for v in Kind.values {
		println('${v.name} ${v.value}')
	}
	println(Kind.@type)
	println([Kind.@type, .b])
	println(@FN)
}
