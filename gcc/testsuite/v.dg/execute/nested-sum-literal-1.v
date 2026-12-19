// A literal given to a sum one of whose variants is a sum that has the
// default type of the literal is that variant, as with the official
// compiler, also for generic sums.
type Inner = f64 | int | string

type Outer = Inner | bool

type GOuter[T] = Inner | T

fn kind(o Outer) string {
	return match o {
		int { 'int ${o}' }
		f64 { 'f64 ${o}' }
		string { 'string' }
		bool { 'bool' }
	}
}

fn gkind[T](o GOuter[T]) int {
	return match o {
		int { 1 }
		f64 { 2 }
		string { 3 }
		T { 4 }
	}
}

fn main() {
	println(kind(5))
	println(kind(2.5))
	println(kind(true))
	println(gkind[bool](1))
	println(gkind[bool](1.5))
	println(gkind[bool](true))
}

// { dg-output-file "nested-sum-literal-1.out" }
