// A shared field initialized from another shared value shares it, as with
// the official compiler, and a lock statement that locks the value through
// both of them locks it once.
struct Holder {
	f shared map[string]int
}

fn main() {
	b := Holder{}
	a := Holder{
		f: b.f
	}
	lock a.f, b.f {
		a.f['a'] = 1
	}
	lock b.f {
		b.f['b'] = 2
	}
	rlock a.f {
		println(a.f.len)
	}
}

// { dg-do run }
// { dg-output "2" }
