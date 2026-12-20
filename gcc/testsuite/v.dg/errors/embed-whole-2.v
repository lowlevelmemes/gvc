// What an embedded struct can be compared, added, indexed and looped over by
// does not make the struct that embeds it so, and an update from another struct
// needs all fields.
// { dg-do compile }

struct In {
mut:
	a []int
	i int
}

fn (a In) < (b In) bool {
	return a.i < b.i
}

fn (a In) + (b In) In {
	return a
}

fn (i In) [] (n int) int {
	return i.a[n]
}

fn (mut i In) next() ?int {
	return none
}

struct Out {
	In
	n u64
}

struct Config {
	w int
	l i64
}

struct Button {
	w int
	h int = 5
}

struct Pos {
	x int
	y int
}

struct Placed {
	Pos
	w int
}

struct Short {
	l u8
}

struct Other {
	w ?int
}

fn main() {
	mut a := Out{}
	b := Out{}
	println(a < b) // { dg-error "Out" }
	println(a + b) // { dg-error "Out" }
	println(a[0]) // { dg-error "cannot index a value of type 'Out'" }
	for x in a { // { dg-error "Out" }
		println(x)
	}
	c := Config{1, 300}
	println(Button{
		...c // { dg-error "struct 'Config' is not compatible with struct 'Button'" }
	})
	println(Placed{
		...c // { dg-error "struct 'Config' is not compatible with struct 'Placed'" }
		x: 1
	})
	println(Short{
		...c // { dg-error "cannot use 'i64' as 'u8' in struct update" }
	})
	println(Other{
		...c // { dg-error "struct 'Config' is not compatible with struct 'Other'" }
	})
}
