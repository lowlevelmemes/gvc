// An integer cast of an `if` or a `match` converts the bools of its branches.
// { dg-do run }
// { dg-output-file "cast-branch-bool-1.out" }

fn f(u bool, a int, b int) i64 {
	return i64(int(if u { u64(a) < u64(b) } else { a < b }))
}

fn main() {
	println(f(true, -1, 2))
	println(f(false, -1, 2))
	println(int(match 3 { 3 { true } else { false } }))
	println(u8(if f(true, 1, 2) == 1 { `a` } else { `b` }))
	println(int(if f(true, 1, 2) == 1 { 2.7 } else { 3.2 }))
	println(f64(if f(true, 1, 2) == 1 { 2 } else { 3 }))
}
