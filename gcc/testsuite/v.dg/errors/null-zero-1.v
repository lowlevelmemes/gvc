// Zero values that hold null references, functions or interfaces are refused
// in safe code where the compiler sees them.
struct Item {
	n int
}

interface Named {
	name() string
}

type Ref = &Item | int

type Wrapped = Holder | int

struct Holder {
	p &Item
}

struct Sums {
	r Ref
}

struct Fixed {
	a [2]&Item
}

__global (
	gsum   Ref // { dg-error "global 'gsum' needs an initializer: its zero value holds a null reference" }
	gnum   int
	gfixed [2]Ref // { dg-error "global 'gfixed' needs an initializer: its zero value holds a null reference" }
)

fn zero[T]() T {
	return $zero(T) // { dg-error "the zero value of '&Item' holds a null reference, which is only allowed in 'unsafe' code" }
}

fn unsafe_zero[T]() T {
	return unsafe { $zero(T) }
}

fn recovers(n int) &Item { // { dg-error "a function that recovers from panics cannot return '&Item', as it then returns its zero value, which holds a null reference; return an option instead" }
	defer {
		recover()
	}
	return &Item{n}
}

fn recovers_result(n int) !&Item { // { dg-error "cannot return '!&Item'" }
	defer {
		recover()
	}
	return &Item{n}
}

fn recovers_option(n int) ?&Item {
	defer {
		recover()
	}
	return &Item{n}
}

fn recovers_number(n int) int {
	defer {
		recover()
	}
	return n
}

fn main() {
	a := Sums{} // { dg-error "field 'Sums.r' must be initialized: its zero value holds a null reference" }
	b := Fixed{} // { dg-error "field 'Fixed.a' must be initialized: its zero value holds a null reference" }
	c := []Ref{len: 2} // { dg-error "arrays of 'Ref' need to be initialized right away, as its zero value holds a null reference" }
	d := []Ref{len: 2, init: Ref(1)}
	e := unsafe { []Ref{len: 2} }
	f := zero[int]()
	g := zero[&Item]()
	h := unsafe_zero[&Item]()
	println('${a} ${b} ${c.len} ${d.len} ${e.len} ${f} ${g} ${voidptr(h)}')
	println('${recovers(1).n} ${recovers_option(2)?.n} ${recovers_number(3)} ${gnum}')
	println(recovers_result(1)!.n)
}
