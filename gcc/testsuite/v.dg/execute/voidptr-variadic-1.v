// A V function's ...voidptr parameter takes what is no pointer by the
// address of a copy, where the integers narrower than int are widened to
// int and f32 to f64, and pointers as they are.
module main

struct Point {
	x int
	y int
}

enum Color {
	red
	green
	blue
}

fn show(pt ...voidptr) {
	println(pt.len)
	println(unsafe { *(&int(pt[0])) })
	println(unsafe { *(&f64(pt[1])) })
	println(unsafe { *(&string(pt[2])) })
	println(unsafe { *(&int(pt[3])) })
	println(unsafe { *(&f64(pt[4])) })
	println(unsafe { *(&u8(pt[5])) })
	println(unsafe { *(&Point(pt[6])) })
	println(unsafe { *(&int(pt[7])) })
	println(unsafe { *(&u64(pt[8])) })
}

fn same(p voidptr, pt ...voidptr) bool {
	return pt.len == 1 && pt[0] == p
}

fn main() {
	x := 3
	y := 2.5
	s := 'str'
	b := u8(200)
	g := f32(1.25)
	show(x, y, s, b, g, true, Point{1, 2}, Color.blue, u64(18446744073709551615))
	show(42, 1.5, 'lit', i8(-3), f32(0.5), false, Point{
		x: -1
	}, u32(4000000000), rune(`é`))
	p := &Point{5, 6}
	println(same(p, p))
	ptrs := [voidptr(p)]
	println(same(p, ...ptrs))
	println(unsafe { same(nil, nil) })
}

// { dg-do run }
// { dg-output-file "voidptr-variadic-1.out" }
