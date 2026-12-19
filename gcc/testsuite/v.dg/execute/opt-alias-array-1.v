// As with the official compiler, options and results of arrays of a type
// are options and results of arrays of an alias of it.
struct Bb {
	s string
}

type Aa = Bb

fn bs_option() ?[]Bb {
	return [Bb{
		s: 'b'
	}]
}

fn bs_result() ![]Bb {
	return [Bb{
		s: 'c'
	}]
}

fn fixed_option() ?[2]Bb {
	return [Bb{
		s: 'd'
	}, Bb{
		s: 'e'
	}]!
}

fn as_option() ?[]Aa {
	return bs_option()
}

fn as_result() ![]Aa {
	return bs_result()
}

fn as_fixed() ?[2]Aa {
	return fixed_option()
}

fn main() {
	a := as_option() or { panic('none') }
	println(a[0].s)
	b := as_result() or { panic(err) }
	println(b[0].s)
	c := as_fixed() or { panic('none') }
	println(c[1].s)
}

// { dg-output-file "opt-alias-array-1.out" }
