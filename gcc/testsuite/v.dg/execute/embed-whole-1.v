// The operators and the str() of an embedded struct are not those of the
// struct that embeds it, and an update keeps what it does not name of an
// embedded struct.
// { dg-do run }
// { dg-output-file "embed-whole-1.out" }

struct Name {
	s string
}

fn (a Name) == (b Name) bool {
	return a.s == b.s
}

fn (n Name) str() string {
	return 'name ${n.s}'
}

struct User {
	Name
	id int
}

struct Pos {
	x int = 7
	y int = 8
}

struct Box {
	Pos
	w int
}

struct Outer {
	Box
	p &int
}

struct Config {
	Pos
	w u8
}

fn same[T](a T, b T) bool {
	return a == b
}

fn main() {
	a := User{Name{'x'}, 1}
	b := User{Name{'x'}, 2}
	println(a == b)
	println(a != b)
	println(a in [b])
	println([a] == [b])
	println([a].index(b))
	println(same(a, b))
	println({
		'k': a
	} == {
		'k': b
	})
	println(a.Name == b.Name)
	println(a.str())
	println(a.Name.str())
	one := Box{
		Pos: Pos{1, 2}
		w:   3
	}
	two := Box{
		...one
		x: 5
	}
	println('${two.x} ${two.y} ${two.w}, ${one.x}')
	n := 5
	three := Outer{
		Box: two
		p:   &n
	}
	four := Outer{
		...three
		y: 6
	}
	println('${four.x} ${four.y} ${four.w} ${*four.p}')
	// From another struct, whose fields may be narrower numbers.
	five := Box{
		...Config{
			Pos: Pos{3, 4}
			w:   200
		}
		x: 9
	}
	println('${five.x} ${five.y} ${five.w}')
}
