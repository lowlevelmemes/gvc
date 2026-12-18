// As with the official compiler, clone() and a spread of an array copy its
// nested arrays too, but not the maps that it holds.
fn main() {
	mut a := [[1, 2]]
	mut b := a.clone()
	b[0][0] = 9
	println(a)
	mut c := [...a]
	c[0][1] = 8
	println(a)
	mut d := [...a, [3]]
	d[0][0] = 7
	println('${a} ${d}')
	mut s := [['x']]
	mut t := [...s]
	t[0] << 'y'
	println('${s} ${t}')
	mut deep := [[[1]]]
	mut e := deep.clone()
	e[0][0][0] = 5
	println('${deep} ${e}')
	mut m := [{
		'k': 1
	}]
	mut n := [...m]
	n[0]['k'] = 5
	println(m)
}

// { dg-do run }
// { dg-output-file "clone-nested-1.out" }
