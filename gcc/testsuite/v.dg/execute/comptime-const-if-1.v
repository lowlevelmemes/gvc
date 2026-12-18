// As with the official compiler, $if of a constant whose bool is known at
// compile time, as one made with $d, is that bool.
const x = $d('x', true)
const y = $d('y', false)
const z = true
const w = 1 == 2

fn main() {
	a := $if x { 1 } $else { 0 }
	b := $if y { 1 } $else { 0 }
	c := $if z { 1 } $else { 0 }
	d := $if w { 1 } $else { 0 }
	e := $if !y && x { 1 } $else { 0 }
	println('${a} ${b} ${c} ${d} ${e}')
}

// { dg-do run }
// { dg-output "1 0 1 0 1" }
