// Any reference gives what it refers to for a result of that type and among
// several values.
// { dg-do run }
// { dg-output-file "result-ref-return-1.out" }

struct Num {
mut:
	n int
}

type Ty = Num | string
type N2 = Num

fn a(p &Num) !Num {
	return p
}

fn b(p &Num) !Ty {
	return p
}

fn c(p &Num) !N2 {
	return p
}

fn d(p &Num) !Num {
	return (p)
}

struct Box {
	p &Num
}

fn e(x Box) !Num {
	return x.p
}

fn give(p &Num) &Num {
	return p
}

fn f(p &Num) !Num {
	return give(p)
}

fn first(p &Num) (Num, int) {
	return give(p), 1
}

fn last(x Box) (int, Num) {
	return 1, x.p
}

fn option(x Box) ?(int, Num) {
	return 1, x.p
}

fn main() {
	n := &Num{4}
	println(a(n)!)
	println(b(n)!)
	println(c(n)!)
	println(d(n)!)
	println(e(Box{n})!)
	println(f(n)!)
	x, _ := first(n)
	_, y := last(Box{n})
	_, z := option(Box{n})?
	println('${x} ${y} ${z}')
}
