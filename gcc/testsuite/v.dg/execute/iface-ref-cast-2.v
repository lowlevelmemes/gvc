// { dg-do run }
// { dg-output-file "iface-ref-cast-2.out" }

interface Countable {
mut:
	count int
}

struct Stack {
mut:
	count int = 4
}

fn (mut s Stack) inc() {
	s.count++
}

type ActionFn = fn (item &Countable)

struct Action {
	actionable &Countable
	action_fn  ActionFn = unsafe { nil }
}

fn on_item(item &Countable) {
	// A reference to what the interface that ITEM refers to holds.
	mut stack := unsafe { &Stack(item) }
	stack.inc()
}

fn main() {
	mut stack := Stack{}
	action := Action{
		actionable: &stack
		action_fn:  on_item
	}
	for _ in 0 .. 3 {
		action.action_fn(action.actionable)
	}
	println(stack.count)
	mut other := Stack{
		count: 10
	}
	c := Countable(&other)
	on_item(&c)
	println(other.count)
}
