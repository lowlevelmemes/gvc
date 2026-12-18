// str() of a null reference to a value with a str() of its own is `&nil`,
// as with the official compiler, whatever the receiver of that str().
module main

struct CustomText[T] {
	value T
}

fn (text &CustomText[T]) str() string {
	return 'custom:${text.value}'
}

struct PlainText {
	value int
}

fn (text &PlainText) str() string {
	return 'plain:${text.value}'
}

struct ValText {
	value int
}

fn (text ValText) str() string {
	return 'val:${text.value}'
}

fn main() {
	text := unsafe { &CustomText[int](nil) }
	println(text.str())
	p := unsafe { &PlainText(nil) }
	println(p.str())
	println('${p}')
	v := unsafe { &ValText(nil) }
	println(v.str())
	good := &ValText{3}
	println(good.str())
	plain := &PlainText{4}
	println(plain.str())
}

// { dg-do run }
// { dg-output-file "nil-str-1.out" }
