// As with the official compiler, an arithmetic operator of a type that
// takes references, `fn (a &Sum) + (b &Sum) &Sum`, is that of references
// to the type, also of an alias of an array, but for `-`, which gives the
// difference of the references.
struct Sum {
	value int
}

fn (a &Sum) + (b &Sum) &Sum {
	return &Sum{
		value: a.value + b.value
	}
}

fn (a &Sum) * (b &Sum) &Sum {
	return &Sum{
		value: a.value * b.value
	}
}

type Vector = []f64

@[heap]
struct HeapArray {
mut:
	data []f64
}

fn new_vector(x f64, y f64) &Vector {
	a := HeapArray{
		data: [x, y]
	}
	return &Vector(&a.data)
}

pub fn (a &Vector) + (b &Vector) &Vector {
	mut res := HeapArray{
		data: []f64{len: a.len}
	}
	for i := 0; i < a.len; i++ {
		res.data[i] = (*a)[i] + (*b)[i]
	}
	return &Vector(&res.data)
}

fn main() {
	a := &Sum{
		value: 2
	}
	b := &Sum{
		value: 3
	}
	c := a + b
	println(c.value)
	println((a * b).value)
	mut v := new_vector(12, 4.5)
	w := new_vector(1, 2)
	x := v + w
	println(*x)
	v = v + w
	println(*v)
}

// { dg-output-file "ref-operator-1.out" }
