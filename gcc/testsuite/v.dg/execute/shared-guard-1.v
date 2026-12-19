// `shared` may be the name that an if guard binds.
// { dg-do run }
// { dg-output-file "shared-guard-1.out" }

fn find(n int) ?int {
	if n > 0 { return n }
	return none
}

fn main() {
	if shared := find(3) {
		println(shared)
	}
	if shared := find(0) {
		println(shared)
	} else {
		println('none')
	}
}
