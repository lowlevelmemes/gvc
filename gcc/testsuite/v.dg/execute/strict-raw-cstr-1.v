// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// The official compiler passes a raw string literal as a C string, and zeros
// for the parameters that the elements of `...args` do not fit.

struct Inner {
	x int = 3
}

struct Outer {
mut:
	inner &Inner = unsafe { nil }
}

fn first(b &u8) u8 {
	return unsafe { b[0] }
}

fn baz(s string) string {
	return '[${s}]'
}

fn bad[T](args ...T) string {
	return baz(...args)
}

// vfmt off
fn allocate[T](mut s T) {
	$for f in T.fields {
		$if f.indirections == 1 {
			s.$(f.name) = &typeof(s.$(f.name)).idx
			{
			}
		}
	}
}
// vfmt on

fn main() {
	println(first(r'raw'))
	println(bad('a'))
	println(bad(3))
	mut o := Outer{}
	allocate(mut o)
	println(o.inner.x)
}

// { dg-output-file "strict-raw-cstr-1.out" }
