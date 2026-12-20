// What makes functions, strings and arrays of raw pointers is for unsafe code.
type Callback = fn (int) int

fn main() {
	v := 5
	p := voidptr(&v)
	mut cb := fn (n int) int {
		return n
	}
	cb = p // { dg-error "'voidptr' may be no function" }
	s := string{ // { dg-error "a string made from its fields is only allowed in 'unsafe' code" }
		str: unsafe { &u8(p) }
		len: 1000
	}
	t := unsafe {
		string{
			str: &u8(p)
			len: 1
		}
	}
	mut a := [1, 2]
	a.push_many(p, 1000) // { dg-error "method 'array.push_many' must be called from an 'unsafe' block" }
	a.grow_len(5) // { dg-error "method 'array.grow_len' must be called from an 'unsafe' block" }
	println('${cb(1)} ${s.len} ${t.len} ${a.len}')
}
