// As with the official compiler, an IError given to an option is its
// payload where the payload can hold an IError, a sum with it as a variant
// or an interface that it implements, and none elsewhere.
interface Any {}

type ErrorOrText = IError | string

fn main() {
	mut a := ?ErrorOrText(none)
	a = IError(error('payload'))
	if x := a {
		println(x is IError)
	} else {
		println('none')
	}
	mut b := ?Any(none)
	b = error('boom')
	if y := b {
		println(y is IError)
	} else {
		println('none')
	}
}

// { dg-do run }
// { dg-output "true(\r\n|\n|\r)true" }
