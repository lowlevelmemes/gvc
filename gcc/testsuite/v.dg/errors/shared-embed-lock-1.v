// As with the official compiler, a shared field is not locked nor passed on
// under the name that an embedded struct promotes it by.
struct Service {
mut:
	entries shared map[string]int
}

struct App {
	Service
}

fn take(shared m map[string]int) int {
	return m['a']
}

fn main() {
	mut t := App{}
	rlock t.entries { // { dg-error "'t.entries' is a field of an embedded struct; lock it as 't.Service.entries'" }
		println(1)
	}
	println(take(shared t.entries)) // { dg-error "expected a shared variable" }
}
