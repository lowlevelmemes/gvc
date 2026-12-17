// Named sum variants, as V's documentation describes them: constructors,
// also of single-variant and generic sums, matches that bind payloads and
// leave the subject as it is, and comptime names.
struct Point {
	x int
	y int
}

type Expr = IntLit(int) | Count(int) | Str(string) | Void

type Payload = Pt(Point) | Inner(Expr)

type Single = Only(int)

type Void = int

type Other = Void | Count(string)

type Opt[T] = Some(T) | Nothing

fn unwrap_or[T](o Opt[T], d T) T {
	return match o {
		Opt.Some(v) { v }
		Opt.Nothing { d }
	}
}

fn main() {
	println(Expr.Count(3))
	println(Payload.Pt(Point{1, 2}) == Payload.Pt(Point{1, 2}))
	println(Payload.Inner(Expr.Void))
	println(Single.Only(4))
	println(Other.Void)
	println(Other.Count('x') != Other.Void)
	mut e := Expr.Count(1)
	match mut e {
		Expr.Count(n) { e = Expr.Count(n + 1) }
		else {}
	}
	println(e)
	println(unwrap_or(Opt[int].Some(3), 0))
	println(unwrap_or(Opt[string].Nothing, 'none'))
	mut names := []string{}
	$for v in Expr.variants {
		names << typeof(v.typ).name
	}
	println(names)
}

// { dg-do run }
// { dg-output-file "named-variant-1.out" }
