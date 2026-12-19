// As with the official compiler, a value of a sum that a match branch of
// several variants narrows converts to another sum that has those
// variants: the variant that it holds does.
struct Unit {
	v int
}

struct Plus {
	a int
}

struct Times {
	b int
}

type Math = Plus | Times

type Numeric = Plus | Times | Unit

fn (m Math) describe(tag string) string {
	return match m {
		Plus { '${tag}:plus ${m.a}' }
		Times { '${tag}:times ${m.b}' }
	}
}

fn show_math(m Math) string {
	return m.describe('show')
}

fn describe(n Numeric) string {
	return match n {
		Unit {
			'unit ${n.v}'
		}
		Plus, Times {
			m := Math(n)
			m.describe('cast') + ' ' + show_math(Math(n))
		}
	}
}

fn main() {
	println(describe(Unit{1}))
	println(describe(Plus{2}))
	println(describe(Times{3}))
}

// { dg-output-file "sum-cast-narrowed-1.out" }
