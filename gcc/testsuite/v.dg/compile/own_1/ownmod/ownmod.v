module ownmod

pub struct Pt {
pub:
	x int
}

// i64 is a function named after a type.
pub fn i64() i64 {
	return 1
}

fn private(n int) int {
	return n * 2
}

const c = ownmod.i64()
const d = ownmod.private(4)

pub fn get() i64 {
	a := ownmod.Pt{
		x: 3
	}
	f := ownmod.private
	return ownmod.c + d + a.x + f(5) + ownmod.private(1)
}

// ownmod is a function named after its module.
pub fn ownmod() int {
	return 6
}
