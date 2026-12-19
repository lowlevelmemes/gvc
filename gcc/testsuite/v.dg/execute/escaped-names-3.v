// A method goes by its name with and without the `@`.
// { dg-do run }
// { dg-output-file "escaped-names-3.out" }

interface Locker {
	@lock() int
}

struct Bb {}

fn (b Bb) @lock() int { return 2 }

fn (b Bb) @plain() int { return 3 }

const @type = 4

__global @shared int

fn generic[T](@match T) T {
	return @match
}

fn main() {
	b := Bb{}
	println(b.lock())
	println(b.plain())
	for l in [Locker(Bb{})] {
		println(l.@lock())
		println(l.lock())
	}
	println(@type)
	@shared = 7
	println(@shared)
	println(generic(5))
	for @in in 0 .. 2 {
		println(@in)
	}
}
