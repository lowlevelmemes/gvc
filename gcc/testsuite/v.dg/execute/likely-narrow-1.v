// As with the official compiler, a condition narrows through _likely_ and
// _unlikely_.
interface IExample {}

struct Example {
	value string
}

fn show(e IExample) string {
	if _likely_(e is Example) {
		return 'Value: ' + e.value
	}
	return '-'
}

fn other(e IExample) string {
	if _unlikely_(e !is Example) {
		return '-'
	} else {
		return e.value
	}
}

fn main() {
	println(show(Example{ value: 'Hello' }))
	println(other(Example{ value: 'Hi' }))
}

// { dg-output-file "likely-narrow-1.out" }
