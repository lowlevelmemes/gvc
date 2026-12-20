// { dg-do compile }
// Nor does a statement in a lock block lock another shared map by itself, but
// for an increment, as with the official compiler.

fn main() {
	shared a := [1]
	shared m := map[string]int{}
	m['a'] = 1
	lock a {
		a << 1
		m['a']++
		m['a'] = 1 // { dg-error "'m' is 'shared' and cannot be locked automatically in a 'lock' or 'rlock' block" }
		m.delete('a') // { dg-error "'m' is 'shared' and cannot be locked automatically in a 'lock' or 'rlock' block" }
	}
	lock a, m {
		m['a'] = a.len
	}
}
