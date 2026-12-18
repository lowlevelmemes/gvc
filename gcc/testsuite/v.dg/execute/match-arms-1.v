// As with the official compiler, `match x {...} or {...}` of an option X is
// `match (x or {...}) {...}`, and the integer literals of arms whose value
// is of a sum promote to f64 next to a float literal.
enum Tri {
	undefined
	mixed
	false_
}

type Num = f64 | int | string

fn main() {
	missing := ?string(none)
	mut t := Tri.undefined
	t = match missing {
		'mixed' { .mixed }
		else { .false_ }
	} or { 'mixed' }
	println(t)
	for k in 1 .. 3 {
		mut m := map[int]Num{}
		m[k] = match k {
			1 { 5 }
			else { 2.5 }
		}
		w := m[k] or { Num(0) }
		println(w is f64)
	}
}

// { dg-do run }
// { dg-output-file "match-arms-1.out" }
