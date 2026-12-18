// As with the official compiler, a reference that a mut parameter refers
// to is captured without `mut` as a copy of the reference, and with `mut`
// as the caller's variable.
@[heap]
struct State {
mut:
	value int
}

fn snapshot(mut state &State) fn () int {
	return fn [state] () int {
		return state.value
	}
}

fn replacer(mut state &State) fn (&State) {
	return fn [mut state] (r &State) {
		state = r
	}
}

fn main() {
	mut state := &State{
		value: 7
	}
	snap := snapshot(mut state)
	state = &State{
		value: 9
	}
	println(snap())
	repl := replacer(mut state)
	repl(&State{
		value: 11
	})
	println(state.value)
}

// { dg-do run }
// { dg-output "7(\r\n|\n|\r)11" }
