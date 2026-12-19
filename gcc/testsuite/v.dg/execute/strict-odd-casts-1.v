// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// The official compiler has `&Iface(p)` of a voidptr hold the voidptr, and casts
// an instance of a generic struct of a sum, to which a match narrows, to the
// sum.

interface IAbc {
	name string
	xyz()
}

struct Abc {
	name string
	x    int = 123
}

fn (a Abc) xyz() {}

type Sum = int | string

struct Wrap[T] {
	value T
}

struct Other[T] {
	n     int
	value T
}

type Opt[T] = Wrap[T] | Other[T]

fn f(i &IAbc) string {
	return '${i}'
}

fn main() {
	mut pi := &IAbc(unsafe { voidptr(u64(0)) })
	println(f(pi))
	i := IAbc(Abc{})
	pi = unsafe { &i }
	println(f(pi))
	o := Opt[Sum](Wrap[Sum]{
		value: 'x'
	})
	match o {
		Wrap[Sum] {
			s := Sum(o)
			println(s)
		}
		Other[Sum] {}
	}
}

// { dg-output-file "strict-odd-casts-1.out" }
