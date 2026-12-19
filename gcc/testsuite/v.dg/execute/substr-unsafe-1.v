// substr_unsafe() checks its bounds in gvc, so safe code may call it.
fn main() {
	s := 'hello world'
	println(s.substr_unsafe(0, 5))
	println(s.substr_unsafe(6, 2147483647))
	println(s.substr_unsafe(0, s.len))
	p := vcalloc(4)
	println(isnil(p))
}

// { dg-output-file "substr-unsafe-1.out" }
