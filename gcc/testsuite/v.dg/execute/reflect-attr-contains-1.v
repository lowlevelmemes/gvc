// `method.attrs.contains(...)`, `... in method.attrs` and `... !in
// method.attrs` are compile-time conditions in `$if`.
struct Routes {}

@['GET /'; inline]
fn (r Routes) list() {}

@['PUT /']
fn (r Routes) put() {}

fn main() {
	$for method in Routes.methods {
		$if method.attrs.contains('inline') {
			println('${method.name} inline')
		}
		$if !method.attrs.contains('inline') {
			println('${method.name} not inline')
		}
		$if method.attrs.contains('PUT /') {
			println('${method.name} puts')
		}
		$if 'inline' !in method.attrs {
			println('${method.name} has no inline')
		}
		$if 'GET /' in method.attrs {
			println('${method.name} gets')
		}
	}
}

// { dg-output-file "reflect-attr-contains-1.out" }
