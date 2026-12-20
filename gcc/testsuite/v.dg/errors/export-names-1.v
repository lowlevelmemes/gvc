// { dg-do compile }
// Two exported functions of one name have the same type, as one may stand for
// the other.

@[export: 'hook']
@[weak]
fn hook(n int) int {
	return n
}

@[export: 'hook']
fn other(s string) int { // { dg-error "'main.other' is exported as 'hook', as 'main.hook' is, which has another type" }
	return s.len
}

@[export: 'strings__repeat_string'] // { dg-bogus "exported name" "no such module here" }
fn third() {
}

fn main() {
	println(hook(5))
	println(other('abc'))
	third()
}
