// { dg-do run }
// { dg-output-file "unsafe-fn-nil-1.out" }
// The official compiler does not look for nil in generic functions, so the body
// of an @[unsafe] one may have it outside unsafe blocks.

struct Cache {
mut:
	n int
}

@[unsafe]
fn cached[T]() int {
	mut static cache := &Cache(nil)
	if isnil(cache) {
		cache = &Cache{
			n: int(sizeof(T))
		}
	}
	cache.n++
	return cache.n
}

fn main() {
	println(unsafe { cached[u64]() })
	println(unsafe { cached[u64]() })
	println(unsafe { cached[u8]() })
}
