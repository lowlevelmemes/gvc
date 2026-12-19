// The attributes of reflected methods by their index are compile-time
// strings, empty past the last.
struct Routes {}

@['GET /']
fn (r Routes) list() {}

@['GET /item'; 'PUT /item']
fn (r Routes) item() {}

fn (r Routes) helper() {}

fn main() {
	$for method in Routes.methods {
		$if method.attrs[0].starts_with('GET ') {
			println('${method.name} gets')
		}
		$if method.attrs[1].starts_with('PUT ') {
			println('${method.name} puts')
		}
		$if method.attrs[0].len == 0 {
			println('${method.name} plain')
		}
	}
}

// { dg-output-file "reflect-attr-index-1.out" }
