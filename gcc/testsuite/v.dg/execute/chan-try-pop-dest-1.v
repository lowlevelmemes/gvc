// { dg-output-file "chan-try-pop-dest-1.out" }
// The destination of try_pop: storage of an element, or a reference to it.
struct Item {
	x int
}

fn main() {
	numbers := chan int{cap: 1}
	mut value := 0
	mut storage := &value
	numbers <- 23
	println(numbers.try_pop(mut storage))
	println(value)
	numbers <- 24
	println(numbers.try_pop(mut &value))
	println(value)
	numbers <- 25
	println(numbers.try_pop(mut value))
	println(value)
	println(numbers.try_pop(mut value))
	items := chan &Item{cap: 1}
	first := &Item{7}
	items <- first
	mut received := &Item(unsafe { nil })
	println(items.try_pop(mut received))
	println(received.x)
}
