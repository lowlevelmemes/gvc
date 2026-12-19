// As with the official compiler, `it` of map() and filter() is the element
// itself, so that `&it` refers to the element of the array.
struct Rect {
mut:
	id     int
	square bool
}

struct Shapes {
mut:
	rects []Rect
}

fn (s Shapes) squares() []&Rect {
	return s.rects.filter(it.square).filter(it.id > 0).map(&it)
}

fn main() {
	mut s := Shapes{}
	s.rects << Rect{1, true}
	s.rects << Rect{2, false}
	s.rects << Rect{3, true}
	sq := s.squares()
	println(sq.len)
	println(voidptr(sq[0]) != voidptr(sq[1]))
	println('${sq[0].id} ${sq[1].id}')
	a := [10, 20, 30]
	refs := a.map(&it)
	println(*refs[2])
	println(voidptr(refs[1]) == voidptr(&a[1]))
}

// { dg-output-file "map-ref-it-1.out" }
