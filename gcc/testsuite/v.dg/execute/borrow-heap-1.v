// A local that is passed by reference without `&`, to a `mut` or reference
// parameter or receiver, lives on the heap when the callee may keep the
// reference, by storing it or by returning it, as one whose address `&`
// takes does.
module main

struct My {
mut:
	n int
}

struct Ref {
mut:
	r &My = unsafe { nil }
}

struct Size {
mut:
	w int
}

struct Button {
	Size
	title string
}

struct Holder {
mut:
	keep fn (mut s Size) &Size = unsafe { nil }
}

struct Box[T] {
mut:
	v T
}

fn (mut a My) self_ref() &My {
	return &a
}

fn (mut r Ref) keep(s &My) {
	r.r = s
}

fn (mut r Ref) store_local() {
	s := My{7}
	r.keep(s)
}

fn keep_mut(mut s My) &My {
	return &s
}

fn pass_on(mut s My) &My {
	return keep_mut(mut s)
}

fn (a My) addr() &My {
	return &a
}

fn (mut s Size) self_ref() &Size {
	return &s
}

fn through_value(mut s Size) &Size {
	return &s
}

fn (mut b Box[T]) inner() &T {
	return &b.v
}

fn elem_ref(mut x Size) &Size {
	return &x
}

fn capture(mut s Size) fn () int {
	return fn [s] () int {
		return s.w
	}
}

fn method_result() &My {
	mut m := My{1}
	return m.self_ref()
}

fn direct() &My {
	mut s := My{9}
	return keep_mut(mut s)
}

fn indirect() &My {
	mut s := My{11}
	return pass_on(mut s)
}

fn value_receiver() &My {
	s := My{13}
	return s.addr()
}

fn embedded() &Size {
	mut b := Button{
		Size:  Size{21}
		title: 'x'
	}
	return b.self_ref()
}

fn fn_value() &Size {
	f := fn (mut s Size) &Size {
		return &s
	}
	mut s := Size{22}
	return f(mut s)
}

fn fn_field() &Size {
	h := Holder{
		keep: through_value
	}
	mut s := Size{23}
	return h.keep(mut s)
}

fn generic() &int {
	mut b := Box[int]{24}
	return b.inner()
}

fn fixed_elem() &Size {
	mut arr := [3]Size{init: Size{25}}
	return elem_ref(mut arr[1])
}

fn closure() fn () int {
	mut s := Size{26}
	return capture(mut s)
}

// Reuses the stack that the functions above returned from.
fn smash() int {
	mut arr := [64]u64{}
	for i in 0 .. 64 {
		arr[i] = 0xdeadbeef
	}
	return int(arr[3])
}

fn main() {
	mut r := Ref{}
	r.store_local()
	smash()
	println(r.r.n)
	a := method_result()
	smash()
	println(a.n)
	b := direct()
	smash()
	println(b.n)
	c := indirect()
	smash()
	println(c.n)
	d := value_receiver()
	smash()
	println(d.n)
	e := embedded()
	smash()
	println(e.w)
	f := fn_value()
	smash()
	println(f.w)
	g := fn_field()
	smash()
	println(g.w)
	h := generic()
	smash()
	println(*h)
	i := fixed_elem()
	smash()
	println(i.w)
	j := closure()
	smash()
	println(j())
}

// { dg-do run }
// { dg-output-file "borrow-heap-1.out" }
