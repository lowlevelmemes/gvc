// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// A variable declared from the capture of a `mut` parameter of a @[heap]
// struct refers to it.
@[heap]
struct Node {
mut:
	n int
}

struct Plain {
mut:
	n int
}

fn (mut r Node) bump(by int) {
	r.n += by
}

fn (mut r Node) run() {
	fn [mut r] () {
		mut a := r
		a.bump(1)
		mut b := ((r))
		b.bump(10)
		mut c := unsafe { r }
		c.bump(100)
		fn [mut a] () {
			mut d := a
			d.bump(1000)
			println(typeof(d).name)
		}()
		println('${typeof(a).name} ${typeof(b).name} ${typeof(c).name}')
	}()
	mut other := r
	other.bump(5)
	println('${typeof(other).name} ${other.n}')
}

fn (mut r Plain) run() {
	fn [mut r] () {
		mut a := r
		a.n = 9
		println(typeof(a).name)
	}()
}

fn main() {
	mut x := &Node{}
	x.run()
	println(x.n)
	mut y := Plain{}
	y.run()
	println(y.n)
}

// { dg-output-file "strict-capture-heap-1.out" }
