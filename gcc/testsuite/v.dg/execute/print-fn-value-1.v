// The functions that print are values too, which take a string, as with the
// official compiler.
fn each(a []string, f fn (string)) {
	for x in a {
		f(x)
	}
}

struct Log {
	write fn (string) = println
}

fn main() {
	f := println
	f('one')
	each(['two', 'three'], print)
	println('')
	each(['four'], println)
	println(typeof(f).name)
	Log{}.write('five')
	fns := {
		'a': println
		'b': print
	}
	fns['a']('six')
	fns['b']('seven\n')
	a := [println, print]!
	println(a)
	a[0]('eight')
}

// { dg-output-file "print-fn-value-1.out" }
