// As with the official compiler, `chan T` and `thread T` among the
// parameters of a function type are types, not parameters `chan` and
// `thread`.
struct Event {
	n int
}

struct Api {
	on_channel fn (chan Event) = fn (events chan Event) {
		events <- Event{7}
	}
	on_thread fn (thread int) int = fn (t thread int) int {
		return t.wait() * 2
	}
}

fn twenty_one() int {
	return 21
}

fn main() {
	api := Api{}
	ch := chan Event{cap: 1}
	api.on_channel(ch)
	println((<-ch).n)
	println(api.on_thread(spawn twenty_one()))
}

// { dg-output-file "fn-type-chan-param-1.out" }
