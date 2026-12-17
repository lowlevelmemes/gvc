// Only single operations on a shared map lock it by themselves, and a
// statement locks one shared map at most: iterating over one, an `if`
// guard on one, and the other uses need an explicit lock block.
module main

struct Stats {
mut:
	hits shared map[string]int
}

fn show(m map[string]int) {
	println(m)
}

fn main() {
	shared m := map[string]int{}
	shared n := map[string]int{}
	s := Stats{}
	for k, v in m { // { dg-error "'m' is 'shared' and needs an explicit 'lock' or 'rlock' block here" }
		println('${k} ${v}')
	}
	if v := m['a'] { // { dg-error "'m' is 'shared' and needs an explicit 'lock' or 'rlock' block here" }
		println(v)
	}
	show(m) // { dg-error "'m' is 'shared' and needs an explicit 'lock' or 'rlock' block here" }
	println(s.hits) // { dg-error "'s.hits' is 'shared' and needs an explicit 'lock' or 'rlock' block here" }
	m['a'] = n['b'] // { dg-error "'n' is 'shared' and cannot be locked automatically while 'm' is" }
	x := m['a'] + s.hits['b'] // { dg-error "'s.hits' is 'shared' and cannot be locked automatically while 'm' is" }
	println(x)
	lock m, n {
		m['a'] = n['b']
	}
}
