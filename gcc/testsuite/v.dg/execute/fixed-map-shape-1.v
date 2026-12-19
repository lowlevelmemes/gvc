// As V's documentation has it, mapping a fixed array keeps its length,
// with elements of what the mapper gives; filtering gives an array.
struct Source {
	value int
}

struct Target {
	value int
}

struct Event {
	values [2]Target
}

type Sources = [2]Source

fn mapped(source Sources) [2]string {
	return source.map(it.value.str()).map('value:' + it)
}

fn identity[T](value T) T {
	return value
}

fn main() {
	source := [Source{1}, Source{2}]!
	event := Event{
		values: source.map(fn (v Source) Target {
			return Target{v.value * 10}
		})
	}
	println(event.values)
	println(mapped(Sources([Source{3}, Source{4}]!)))
	doubled := [1, 2, 3]!.map(it * 2)
	println(typeof(doubled).name)
	println(doubled)
	println(typeof(doubled.map(|x| f64(x) / 4)).name)
	println(doubled.map(it > 2).len)
	println(doubled.filter(it > 2))
	println(typeof(doubled.filter(it > 2)).name)
	result := identity([5, 6]!.map(it + 1))
	println(typeof(result).name)
	println(result == [6, 7]!)
	names := ['a', 'bc']!
	println(names.map(it.len))
	println(names.map(it.runes()))
}

// { dg-output-file "fixed-map-shape-1.out" }
