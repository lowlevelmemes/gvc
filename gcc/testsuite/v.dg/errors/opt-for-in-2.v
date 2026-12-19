// As with the official compiler, options of maps and strings cannot be
// iterated.
fn ages(m ?map[string]int) {
	for k, v in m { // { dg-error "cannot iterate" }
		println('${k} ${v}')
	}
}

fn chars(s ?string) {
	for c in s { // { dg-error "cannot iterate" }
		println(c)
	}
}

fn main() {
	ages(none)
	chars(none)
}
