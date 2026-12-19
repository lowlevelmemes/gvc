// { dg-do run }
// As with the official compiler, `$if T is &V` holds for references, though
// not for their aliases, and V is the type that T refers to in the branch.

type Ref = &int

fn name_of[U]() string {
	return typeof[U]().name
}

fn pn[T](val T) string {
	s := $if T is &V { 'ref ' + name_of[V]() } $else { 'none' }
	return s
}

fn pk[T](val T) string {
	$if T is &V {
		w := []V{}
		return typeof(w).name + ' ${sizeof(V)}'
	} $else {
		return 'none'
	}
}

fn depth[T](val T) int {
	$if T is &V {
		return 1 + depth[V](*val)
	} $else {
		return 0
	}
}

fn main() {
	x := 5
	px := &x
	println(pn(px))
	println(pn(x))
	println(pn('s'))
	println(pn([1]))
	println(pn(Ref(px)))
	println(pk(px))
	println(pk(&px))
	println(depth(&px))
}

// { dg-output-file "comptime-ref-pattern-1.out" }
