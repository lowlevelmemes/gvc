// { dg-do run }
// { dg-output-file "iface-ref-arg-1.out" }
// Values given to the reference parameters of the methods of interfaces are
// passed by reference, and live as long as what a method keeps of them.  The
// official compiler leaves the reference that store() has kept dangling.

struct Req {
mut:
	n int
}

struct Res {
	s string
}

interface Down {
mut:
	finish(r &Req, s &Res) !
	keep(r &Req)
	last() int
}

struct Quiet {
mut:
	kept []&Req
}

fn (mut q Quiet) finish(r &Req, s &Res) ! {
	println('${r.n} ${s.s}')
}

fn (mut q Quiet) keep(r &Req) {
	q.kept << unsafe { r }
}

fn (mut q Quiet) last() int {
	return q.kept.last().n
}

fn make(n int) Req {
	return Req{n}
}

fn store(mut d Down, n int) {
	mut r := make(n)
	d.keep(r)
	r.n += 100
	println(d.last())
}

fn overwrite(depth int) int {
	mut a := [32]int{init: index + depth}
	return if depth == 0 { a[3] } else { overwrite(depth - 1) + a[5] }
}

fn run(mut d Down) ! {
	mut req := make(4)
	mut res := Res{}
	defer {
		d.finish(req, res) or {}
	}
	res = Res{'done'}
	req.n++
	d.finish(make(9), Res{'value'})!
	d.finish(&req, &res)!
}

fn main() {
	mut d := Down(Quiet{})
	run(mut d)!
	store(mut d, 1)
	println(overwrite(20) != 0)
	println(d.last())
	d.keep(make(7))
	println(overwrite(20) != 0)
	println(d.last())
}
