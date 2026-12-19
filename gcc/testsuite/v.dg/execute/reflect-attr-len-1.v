// The numbers of the attributes and parameters of a reflected method are
// compile-time integers in `$if`.
struct Routes {}

@['GET /'; inline]
fn (r Routes) list() {}

@['PUT /']
fn (r Routes) put(_ int, _ string) {}

fn (r Routes) helper(_ int) {}

fn main() {
	$for method in Routes.methods {
		$if method.attrs.len > 1 {
			println('${method.name} several')
		}
		$if method.attrs.len == 0 {
			println('${method.name} none')
		}
		$if method.args.len >= 2 {
			println('${method.name} takes two')
		}
		$if method.params.len < 1 {
			println('${method.name} takes none')
		}
	}
}

// { dg-output-file "reflect-attr-len-1.out" }
