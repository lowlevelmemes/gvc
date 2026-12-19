// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// So does it after an else that ends in `assert false`.
type Command = Assign | Call

struct Assign {}

struct Call {
mut:
	text string
}

fn pick(x Command) string {
	if x is Call {
		println('call')
	} else {
		assert false
	}
	return x.text
}

fn main() {
	println(pick(Command(Call{'t'})))
	mut arr := [&Command(Call{})]
	mut p := &arr[0]
	if mut p is Call {
		p.text = 'x'
	} else {
		assert false
	}
	println(unsafe { typeof(p) })
}

// { dg-output-file "strict-narrow-assert-1.out" }
