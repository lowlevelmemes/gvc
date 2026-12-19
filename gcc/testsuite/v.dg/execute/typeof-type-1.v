// As with the official compiler, `typeof(expr)` written as a type names
// the type of the expression, which is not evaluated, where it is written:
// in array initializers, declarations and the signatures of function
// literals, whose result type sees their parameters.
struct Row {
	id    int
	title string
}

struct App {
	rows  []Row
	count int
}

fn calls() int {
	println('evaluated')
	return 1
}

fn identity[T](value T) T {
	return value
}

fn build[A](mut app A) (int, []string, int) {
	count := fn [mut app] [A]() typeof(app.count) {
		return app.count * 2
	}
	mut picked := []typeof(app.rows[0]){}
	picked << app.rows[1]
	labels := app.rows.map(fn (item typeof(app.rows[0])) string {
		return item.title
	})
	return count(), labels, picked[0].id
}

fn main() {
	mut app := App{
		count: 21
		rows:  [Row{7, 'a'}, Row{8, 'b'}]
	}
	println(build(mut app))
	base := 2.5
	half := fn [base] () typeof(base) {
		return base / 2
	}
	println(half())
	x := 1.5
	f := fn (x string) typeof(x) {
		return x + '!'
	}
	println(f('hi'))
	println(x)
	mut items := []typeof(identity('s')){}
	items << 'one'
	println(items)
	mut numbers := []typeof(identity(3)){}
	numbers << 4
	println(typeof(numbers).name)
	mut nothing := []typeof(calls()){}
	println(nothing.len)
	m := map[string]typeof(base){}
	println(typeof(m).name)
}

// { dg-output-file "typeof-type-1.out" }
