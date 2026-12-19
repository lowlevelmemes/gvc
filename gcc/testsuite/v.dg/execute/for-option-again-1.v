// { dg-do run }
// Each iteration over the array of an option reads the option again: a new
// array goes on, and none ends the loop.
fn swap(mut words ?[]string) int {
	mut total := 0
	for word in words {
		total = total * 10 + word.len
		words = ['xyz', 'zz', 'zzzz', 'q']
	}
	return total
}

fn grow(mut words ?[]string) int {
	mut total := 0
	for word in words {
		total = total * 10 + word.len
		if total < 10 {
			if mut w := words {
				w << 'abcde'
			}
		}
	}
	return total
}

fn local() int {
	mut words := ?[]string(['ab', 'c'])
	mut total := 0
	for word in words {
		total = total * 10 + word.len
		words = none
	}
	return total
}

fn local2() int {
	mut words := ?[]string(['ab', 'c'])
	mut total := 0
	for word in words {
		total = total * 10 + word.len
		words = ['xyz', 'zz', 'zzzz', 'q']
	}
	return total
}

fn main() {
	mut a := ?[]string(['ab', 'c'])
	println(swap(mut a))
	mut b := ['ab', 'c']
	println(swap(mut b))
	println(b)
	mut c := ['ab', 'c']
	println(grow(mut c))
	println(c)
	println(local())
	println(local2())
}

// { dg-output-file "for-option-again-1.out" }
