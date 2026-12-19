// As with the official compiler, spawn calls generic functions and methods,
// with type arguments given or inferred.
fn send[T](c chan string, s T) {
	c <- '${typeof(s).name}: ${s}'
}

fn double[T](x T) T {
	return x * 2
}

struct Box[T] {
	v T
}

fn (b Box[T]) twice() T {
	return b.v + b.v
}

fn main() {
	c := chan string{cap: 2}
	t1 := spawn send[string](c, 'abcd')
	t1.wait()
	println(<-c)
	t2 := spawn send(c, 42)
	t2.wait()
	println(<-c)
	h := spawn double(21)
	println(h.wait())
	hf := spawn double[f64](1.25)
	println(hf.wait())
	b := Box[int]{5}
	hb := spawn b.twice()
	println(hb.wait())
}

// { dg-output-file "spawn-generic-1.out" }
