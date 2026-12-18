// { dg-output-file "reflect-type-match-1.out" }
// A match on the type of a reflected field, and `f.$(f.name)` of the field
// variable in typeof.
struct Test {
	a int
	b []int
	c map[int]string
	d []?int
	e string
}

fn main() {
	$for f in Test.fields {
		name := typeof(f.$(f.name)).name
		match f.typ {
			int { println('${f.name}: int (${name})') }
			[]int { println('${f.name}: []int (${name})') }
			map[int]string { println('${f.name}: map (${name})') }
			[]?int { println('${f.name}: []?int (${name})') }
			else { println('${f.name}: other (${name})') }
		}
	}
}
