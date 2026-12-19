// The uses of attribute schemas give each field once, of its type.
enum Method {
	get
	post
}

@[attribute]
struct Route {
	path   string
	count  int
	method Method
}

@[attribute]
struct WithDefault {
	n int = 1 // { dg-error "cannot have a default value" }
}

@[Route('/a', count: 1, method: .get)]
@[Route('/b', count: 2, method: .post)] // { dg-error "duplicate attribute" }
fn a() {}

@[Route(1, count: 'x', method: .put)] // { dg-error "expects a string" }
// { dg-error "expects an integer" "" { target *-*-* } .-1 }
// { dg-error "is not a value of enum" "" { target *-*-* } .-2 }
fn b() {}

@[Route('/c', 2, .get, 4)] // { dg-error "expects 3 positional arguments" }
fn c() {}

@[Route('/d', count: 1, extra: 2, method: .get)] // { dg-error "unknown field" }
fn d() {}

@[Route('/e', method: .get)] // { dg-error "is missing field" }
fn e() {}

@[Route('/f', path: '/g', count: 1, method: .get)] // { dg-error "duplicate field" }
fn f() {}

fn main() {
}
