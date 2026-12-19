// { dg-do run }
// As V's documentation has it, an address into the buffer of an array or of a
// string does not move the local that has the array to the heap, unlike one of
// what is in the local.

struct Req {
	buf []u8
	pos int
	len int
}

struct Fixed {
	buf [4]u8
}

@[noinline]
fn view(r Req) string {
	return unsafe { tos(&r.buf[r.pos], r.len) }
}

@[noinline]
fn view_local(buf []u8) string {
	r := Req{
		buf: buf
		pos: 4
		len: 3
	}
	return unsafe { tos(&r.buf[r.pos], r.len) }
}

@[noinline]
fn in_local(c u8) &u8 {
	f := Fixed{[c, c, c, c]!}
	return unsafe { &f.buf[1] }
}

fn churn() int {
	mut values := [128]int{}
	for i in 0 .. values.len {
		values[i] = i
	}
	return values[127]
}

fn main() {
	buf := 'GET /index'.bytes()
	mut sum := view_local(buf).len + view(Req{buf, 4, 3}).len
	before := gc_heap_usage().total_bytes
	for _ in 0 .. 1000 {
		sum += view_local(buf).len
		sum += view(Req{buf, 4, 3}).len
	}
	println(gc_heap_usage().total_bytes - before)
	println(sum)
	println(view_local(buf))
	p := in_local(`x`)
	println(churn())
	println(unsafe { *p }.ascii_str())
}

// { dg-output-file "address-in-buffer-1.out" }
