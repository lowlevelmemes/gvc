interface Named {
	name string
}

struct User {
	name string
	age  int
}

fn longest[T](a T, b T) T {
	return if a.name.len >= b.name.len { a } else { b }
}

type Number = int | f64

fn half[T](x T) T {
	return x / 2
}

struct Expect[T] {
	value T
}

fn (e Expect[T]) get() T {
	return e.value
}

type Opt[T] = Some(T) | Nothing

type Expr = IntLit(int) | Count(int) | Str(string) | Void

fn describe(e Expr) string {
	return match e {
		Expr.IntLit(n) { 'literal ${n}' }
		Expr.Count(n) { 'count ${n}' }
		Expr.Str(s) { 'string ${s}' }
		Expr.Void { 'void' }
	}
}

struct PathError {
	Error
	path string
}

fn (err PathError) msg() string {
	return 'Failed to open path: ${err.path}'
}

fn try_open(path string) ! {
	return PathError{
		path: path
	}
}

fn maybe(n int) ?int {
	if n < 0 {
		return none
	}
	return n * 2
}

fn checked(n int) !int {
	if n < 0 {
		return error_with_code('negative', 42)
	}
	return n * 3
}

fn propagate(n int) !int {
	return checked(n)! + 1
}

fn connect(url string, timeout ?int) string {
	t := timeout or { 1000 }
	return '${url} -> ${t}'
}

interface Adoptable {}

fn (a Adoptable) speak() string {
	return 'adopt me!'
}

struct Cat {}

fn (c Cat) speak() string {
	return 'meow!'
}

pub interface Reader {
mut:
	read(mut buf []u8) ?int
}

pub interface Writer {
mut:
	write(buf []u8) ?int
}

pub interface ReaderWriter {
	Reader
	Writer
}

struct Pipe {
mut:
	data []u8
}

fn (mut p Pipe) read(mut buf []u8) ?int {
	n := copy(mut buf, p.data)
	return n
}

fn (mut p Pipe) write(buf []u8) ?int {
	p.data << buf
	return buf.len
}

fn main() {
	println(longest(User{ name: 'ana' }, User{ name: 'leonor' }).name)
	println(half(7))
	println(half(1.5))
	a := Expect[[]int]{
		value: [1, 2, 3]
	}
	println(a.get())
	e := Expr.Count(3)
	println(describe(e))
	println(e)
	println(e is Expr.Count)
	println(e == Expr.IntLit(3))
	println(describe(Expr.Void))
	o := Opt[int].Some(3)
	println(o)
	println(o is Opt[int].Some)
	try_open('/tmp') or { println(err) }
	try_open('/tmp') or {
		if err is PathError {
			println('path error: ${err.path}')
		}
	}
	println(maybe(4) or { 9 })
	println(maybe(-1) or { 9 })
	println(checked(-1) or { err.code() })
	println(propagate(2) or { -1 })
	propagate(-5) or { println('${err.msg()} ${err.code()}') }
	if v := maybe(5) {
		println(v)
	}
	if v := checked(-1) {
		println(v)
	} else {
		println('else: ${err}')
	}
	x := ?int(none)
	println(x == none)
	println(connect('https://vlang.io'))
	println(connect('https://vlang.io', 5000))
	cat := Cat{}
	println(cat.speak())
	ad := Adoptable(cat)
	println(ad.speak())
	if ad is Cat {
		println(ad.speak())
	}
	mut p := Pipe{}
	mut rw := ReaderWriter(p)
	rw.write('hey'.bytes()) or {}
	mut buf := []u8{len: 3}
	n := rw.read(mut buf) or { 0 }
	println('${n} ${buf.bytestr()}')
}

// { dg-do run }
// { dg-output-file "types3.out" }
