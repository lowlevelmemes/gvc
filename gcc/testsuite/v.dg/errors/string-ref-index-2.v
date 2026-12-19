// { dg-do compile }

fn param(s &string) string {
	return s[0] // { dg-error "unsafe" }
}

fn main() {
	s := 'xyz'
	t := &s
	println(t[1]) // { dg-error "unsafe" }
	println(param(t))
}
