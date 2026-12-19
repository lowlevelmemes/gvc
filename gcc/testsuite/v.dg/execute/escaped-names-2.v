// Functions, methods and variables named with an `@`.
// { dg-do run }
// { dg-output-file "escaped-names-2.out" }

struct Ss {
	@type int = 4
	type2 int
}

fn (s Ss) @match(n int) int {
	println(@FN)
	println(@METHOD)
	println(@LOCATION.all_after_last(' '))
	return n
}

fn @lock() {
	println(@FN)
	println(@LOCATION.all_after_last(' '))
}

fn @plain() {
	println(@FN)
}

struct Ph {
	a  int
	@b int
}

fn main() {
	s := Ss{}
	println(s.@match(1))
	println(s.match(2))
	@lock()
	@plain()
	println(s.@type)
	p := Ph{1, 2}
	println(p.a + p.@b)
	println(p)
	println(Ph{ @b: 3, a: 2 })
	$for f in Ph.fields {
		println(f.name)
	}
	$for m in Ss.methods {
		println(m.name)
		println(s.$m(5))
	}
	f := s.@match
	println(typeof(f).name)
	@type := 5
	println(@type)
	println('${@type}')
}
