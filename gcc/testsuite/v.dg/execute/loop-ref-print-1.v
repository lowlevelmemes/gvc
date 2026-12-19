// The variable of a loop over a reference to an array, and what copies or
// captures it, print as the element, and that over a map as a reference.
// { dg-do run }
// { dg-output-file "loop-ref-print-1.out" }

struct Num {
mut:
	n int
}

struct Cu {
	n int
}

fn (c Cu) str() string {
	return 'cu${c.n}'
}

type Ty = Num | string
type Nums = []int

enum Co {
	a
	b
}

fn show(t &Num) string {
	return '${t}'
}

fn copies() {
	for x in &[5] {
		println(x)
		println('${x}')
		println(x.str())
	}
	nums := [Num{1}]
	for x in &nums {
		y := x
		z := y
		println(z)
		println(y.str())
		mut w := unsafe { x }
		println(w)
		a := [x, y]
		println(a)
		o := ?&Num(x)
		println(o)
		dump(y)
	}
	for x in &[true] {
		println(x)
	}
	for x in &[1.5] {
		println(x)
	}
	for mut x in &[Num{3}] {
		println('${x}')
	}
	rs := [&Num{4}]
	for x in rs {
		println(x)
		println(x.str())
	}
	for x in &rs {
		println(x)
		println(x.str())
	}
}

fn main() {
	copies()
	nums := [Num{1}]
	for x in &nums {
		println('${x}')
		dump(x)
		y := x
		println(y)
		println([x])
		println(show(x))
		f := fn [x] () {
			println(x)
		}
		f()
		println((x))
		println(x == &nums[0])
	}
	mut ms := [Num{2}]
	for mut x in &ms {
		x.n++
		println(x)
		println(x.str())
	}
	for x in &[3]Num{} {
		println(x)
		break
	}
	for x in &[Cu{4}] {
		println(x)
		println(x.str())
	}
	for x in &['s'] {
		println(x)
	}
	for x in &[Co.b] {
		println(x)
	}
	for x in &[5] {
		println(*x)
	}
	for x in &[[1, 2]!] {
		println(x)
		println(x.str())
	}
	for x in &[{
		'a': 1
	}] {
		println(x)
		println(x.str())
	}
	for x in &[Nums([6])] {
		println(x)
	}
	for i, x in &nums {
		println('${i} ${x}')
	}
	r := &nums
	for x in r {
		println(x)
	}
	for k, x in &{
		'z': Num{7}
	} {
		println('${k} ${x}')
		println(x.str())
	}
	for _, x in &{
		'z': Ty('q')
	} {
		println(x)
		println(x.str())
	}
	if true {
		for x in &nums {
			if x.n == 1 {
				println(x)
			}
		}
	}
}
