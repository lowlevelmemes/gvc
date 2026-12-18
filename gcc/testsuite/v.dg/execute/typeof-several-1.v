// As with the official compiler, typeof in a match branch of several
// variants names the variant that the subject holds.
struct Foo {
	num int
}

struct Bar {
	text string
}

struct Baz {
	text string
}

type FBB = Bar | Baz | Foo

fn main() {
	arr := [FBB(Bar{'b'}), Baz{'z'}, Foo{1}]
	for a in arr {
		match a {
			Foo {
				println('foo ${typeof(a).name}')
			}
			Bar, Baz {
				println(a.text)
				println('${a.text}')
				println('${typeof(a).name} ${a.text}')
			}
		}
	}
}

// { dg-do run }
// { dg-output-file "typeof-several-1.out" }
