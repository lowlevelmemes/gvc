// { dg-do run }
// Closures capture the variables of `$for` loops, as with the official
// compiler.

struct Obj {
mut:
	a int
	b int
}

fn (o Obj) one() int {
	return 1
}

fn (o Obj) two() int {
	return 2
}

enum Color {
	red
	green
}

fn run(f fn () string) string {
	return f()
}

fn main() {
	x := Obj{3, 4}
	$for field in Obj.fields {
		println(run(fn [x, field] () string {
			y := x.$(field.name)
			return '${field.name}=${y}'
		}))
	}
	$for m in Obj.methods {
		println(run(fn [x, m] () string {
			y := x.$m()
			return '${m.name}=${y}'
		}))
	}
	$for v in Color.values {
		println(run(fn [v] () string {
			return '${v.name}=${int(v.value)}'
		}))
	}
}

// { dg-output-file "closure-comptime-var-1.out" }
