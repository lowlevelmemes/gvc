// { dg-do run }
// Values of enums that functions compute while compiling, which use those of
// enums declared later, and of their own enum.

@[comptime]
fn inc(value int) int {
	return value + 1
}

enum First {
	value = inc(int(Middle.value))
}

enum Middle {
	value = int(Last.next)
}

enum Last {
	start      = 40
	next
	from_first = inc(int(First.value))
	after
}

enum Again {
	first  = inc(int(Other.value))
	second = 40
	third
}

enum Other {
	value = int(Again.third)
}

const size = $comptime(int(Last.after))

fn main() {
	println(int(First.value))
	println(int(Last.from_first))
	println(int(Last.after))
	println(int(Again.first))
	println(int(Other.value))
	println($comptime(int(First.value)))
	println(size)
	println(First.value)
}

// { dg-output-file "enum-comptime-forward-1.out" }
