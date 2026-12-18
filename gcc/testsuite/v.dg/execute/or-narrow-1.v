// As with the official compiler, tests joined by || narrow nothing, also
// after an `if` whose body leaves when the condition holds.
struct Aa {
	x int
}

struct Bb {}

type Ss = Aa | Bb

fn f(s Ss, skip bool) string {
	if s !is Aa || skip {
		return 'skip'
	}
	return typeof(s).name
}

fn g(o ?int, skip bool) string {
	if o == none || skip {
		return 'skip'
	}
	return typeof(o).name
}

fn main() {
	println(f(Aa{1}, false))
	println(g(3, false))
}

// { dg-do run }
// { dg-output "Ss(\r\n|\n|\r)\\?int" }
