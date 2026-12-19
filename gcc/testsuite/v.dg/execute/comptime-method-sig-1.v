// { dg-do run }
// A reflected method is of the function types of its signature, without its
// receiver.
type Fa = fn (f32) bool

type Fb = fn (f32) int

type Fc = fn (mut Foo, f32) bool

struct Foo {
	n int
}

fn (mut f Foo) a(x f32) bool {
	return true
}

fn (f Foo) b(x f32) int {
	return 1
}

fn kinds[T]() {
	$for m in T.methods {
		$if m is Fa {
			println('${m.name} Fa')
		} $else {
			println('${m.name} not Fa')
		}
		$if m !is Fb {
			println('${m.name} not Fb')
		}
		$if m is Fc {
			println('${m.name} Fc')
		}
		$if m is $function {
			println('${m.name} function')
		}
		$if m is fn (f32) bool {
			println('${m.name} signature')
		}
	}
}

fn main() {
	kinds[Foo]()
}

// { dg-output-file "comptime-method-sig-1.out" }
