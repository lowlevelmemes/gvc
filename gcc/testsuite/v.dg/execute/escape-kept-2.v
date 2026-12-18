// What a callee keeps a reference to lives on the heap: arguments of
// variadic references, of references under an alias, the parts of locals
// passed with `&`, temporaries and the bindings of select receives.
struct Big {
mut:
	v [4]int
	n int
}

type BigRef = &Big

fn keep_nth(i int, xs ...&Big) &Big {
	return xs[i]
}

fn keep_alias(p BigRef) BigRef {
	return p
}

fn keep_int(p &int) &int {
	return p
}

fn keep_big(b &Big) &Big {
	return b
}

fn make(n int) Big {
	return Big{
		v: [n, n, n, n]!
		n: n
	}
}

fn overwrite_stack() int {
	b := [7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7]!
	return b[3]
}

@[noinline]
fn from_variadic() &Big {
	a := make(1)
	b := make(2)
	return keep_nth(1, a, b)
}

@[noinline]
fn from_alias() BigRef {
	a := make(3)
	return keep_alias(a)
}

@[noinline]
fn from_field() &int {
	s := make(4)
	return unsafe { keep_int(&s.n) }
}

@[noinline]
fn from_temporary() &Big {
	return keep_big(make(5))
}

@[noinline]
fn from_select(ch chan Big) &Big {
	select {
		b := <-ch {
			return keep_big(b)
		}
	}
	panic('no value')
}

fn main() {
	v := from_variadic()
	al := from_alias()
	f := from_field()
	t := from_temporary()
	ch := chan Big{cap: 1}
	ch <- make(6)
	s := from_select(ch)
	println(overwrite_stack())
	println('${v.n} ${v.v[3]}')
	println('${al.n} ${al.v[3]}')
	println(*f)
	println('${t.n} ${t.v[3]}')
	println('${s.n} ${s.v[3]}')
}

// { dg-do run }
// { dg-output "7(\r\n|\n|\r)2 2(\r\n|\n|\r)3 3(\r\n|\n|\r)4(\r\n|\n|\r)5 5(\r\n|\n|\r)6 6" }
