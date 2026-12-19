// As with the official compiler, a function may return a shared value,
// its shared variable's block, which `shared x := f()` shares.
struct St {
mut:
	x f64
}

fn f() shared St {
	shared x := St{
		x: 3.25
	}
	return x
}

fn g(good bool) !shared St {
	if !good {
		return error('no shared St created')
	}
	shared x := St{
		x: 12.75
	}
	return x
}

fn h(good bool) f64 {
	shared x := g(good) or {
		shared d := St{
			x: 37.5
		}
		d
	}
	lock x {
		x.x += 1
	}
	return rlock x {
		x.x
	}
}

fn main() {
	shared x := f()
	val := rlock x {
		x.x
	}
	println(val)
	println(h(true))
	println(h(false))
}

// { dg-output-file "shared-return-1.out" }
