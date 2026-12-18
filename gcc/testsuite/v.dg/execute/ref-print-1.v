// References print as the official compiler prints them: `&` and the
// value for aggregates, the value for enums, `&&` and the value further
// down for strings and enums, their address otherwise; inside other
// values as `&` and the value, or `&nil`.
module main

struct Point {
	x int
}

enum Colour {
	red
	green
}

struct Refs {
	pi  &int
	pp  &Point
	pc  &Colour
	ppi &&int
	oi  ?&int
	on  ?&int
	ps  &string
	vp  voidptr
	np  &int = unsafe { nil }
	f   fn () = unsafe { nil }
	g   fn (int) string = name
	t   thread
	ts  thread string
	ch  chan int
	vs  []voidptr
	hid int @[str: skip]
}

fn name(i int) string {
	return 'n${i}'
}

fn task() string {
	return 'done'
}

fn main() {
	i := 42
	p := Point{3}
	c := Colour.green
	s := 'hi'
	pi := &i
	pp := &p
	pc := &c
	ps := &s
	println(pp)
	println(&pp)
	println(pc)
	println(&pc)
	println(&ps)
	println('${pp} ${pc} ${&pc} ${&ps}')
	println('${pi}' == u64(voidptr(pi)).hex())
	println('${ps}' == u64(voidptr(ps)).hex())
	println(pi.str() == u64(voidptr(pi)).hex())
	v := voidptr(u64(42))
	println(v)
	println('${v}')
	println([v])
	np := &int(unsafe { nil })
	println(np)
	println(&Point(unsafe { nil }))
	r := Refs{
		pi:  &i
		pp:  &p
		pc:  &c
		ppi: &pi
		oi:  &i
		ps:  &s
		vp:  v
		ts:  spawn task()
		ch:  chan int{cap: 2}
		vs:  [v]
		hid: 7
	}
	println(r)
	println({
		'a': &i
	})
	println([&i, &i])
	println([&s])
	println(name)
	println(task)
	println(r.ts.wait())
}

// { dg-do run }
// { dg-output-file "ref-print-1.out" }
