// As with the official compiler, in the strictly conforming mode single
// operations on a shared array lock it by themselves, as those on a shared
// map do.
const iterations = 20000

fn bump(shared b []int, i int) {
	for _ in 0 .. iterations {
		b[i]++
	}
}

fn push(shared b []int, n int) {
	for _ in 0 .. iterations {
		b << n
	}
}

fn main() {
	shared a := [1, 2, 7, 5]
	t := spawn bump(shared a, 2)
	for _ in 0 .. iterations {
		a[2]++
	}
	t.wait()
	x := a[2]
	println(x)
	shared c := []int{}
	t1 := spawn push(shared c, 1)
	t2 := spawn push(shared c, 2)
	t1.wait()
	t2.wait()
	n := c.len
	println(n)
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// { dg-output "40007(\r\n|\n|\r)40000" }
