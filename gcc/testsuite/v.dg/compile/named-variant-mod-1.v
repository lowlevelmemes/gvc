// The named variants of a sum type of another module are named with its
// module, and those of generic sums with their type arguments.
import nvmod

fn main() {
	s := nvmod.Shape.Square(2.0)
	println(s is nvmod.Shape.Square)
	match nvmod.unit() {
		nvmod.Shape.Circle(r) { println(r) }
		else {}
	}
	n := nvmod.Shape.Nothing
	println(n)
	c := nvmod.Choice[nvmod.Shape].Value(nvmod.Shape.Nothing)
	match c {
		nvmod.Choice[nvmod.Shape].Value(payload) { println(payload) }
		nvmod.Choice[nvmod.Shape].Empty {}
	}
}
