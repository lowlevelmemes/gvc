// What the official compiler converts though V's documentation does not: a
// bound method for a function of a voidptr, a fixed array for the address of
// its elements, integers for enum fields in reflection loops, the address of a
// reference to a @[heap] struct for the reference there, and globals that
// start out as references to aliases of aliases of fixed arrays, which it
// indexes as pointers to arrays.
type Row = [4]int
type Vals = Row

enum Kind {
	one = 1
	two
}

struct Pair {
mut:
	a Kind
	b Kind
}

@[heap]
struct Link {
mut:
	name string
	next &Link = unsafe { nil }
}

struct Ctx {
	frame fn (voidptr) int
}

@[heap]
struct App {
	msg string = 'hello'
}

fn (a &App) len() int {
	return a.msg.len
}

__global g = &Vals{init: 8}

fn element[T](a &T) string {
	return T.name
}

fn made[T](a &T) T {
	return T{}
}

fn reflect[T](mut t T, depth int) {
	$for f in T.fields {
		$if f is string {
			t.$(f.name) = 'link ${depth}'
		} $else $if f is $pointer {
			if depth < 2 {
				println(element(&t.$(f.name)))
				mut e := made(&t.$(f.name))
				reflect(mut e, depth + 1)
				t.$(f.name) = &e
			}
		}
	}
}

fn main() {
	app := &App{}
	c := Ctx{
		frame: app.len
	}
	println(c.frame(app))
	p := unsafe { &&char([c'a', c'b', nil]!) }
	println(unsafe { cstring_to_vstring(*p) })
	mut s := Pair{}
	$for f in Pair.fields {
		s.$(f.name) = 2
	}
	println(s)
	mut l := Link{}
	reflect(mut l, 0)
	println('${l.name} ${l.next.name} ${l.next.next.name}')
	unsafe {
		g[0][3] = 29
		println(g[0])
	}
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "strict-conv-1.out" }
