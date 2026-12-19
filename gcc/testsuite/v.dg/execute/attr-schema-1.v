// Attributes whose names are schemas that `@[attribute]` declares have
// the fields of the schema where `$if attr is Schema` narrows them, bound
// by position and by name, numbers as V reads them.
enum Method {
	get
	post
}

@[attribute]
struct Route {
	path   string
	count  int
	active bool
}

@[attribute]
struct Endpoint {
	method Method
	name   string
}

@[attribute: 'fn'; repeatable]
struct Flag {
	param         string
	default_value bool
}

@[Route('/index', count: 3, active: true)]
@[deprecated: 'old']
@[Endpoint(method: .post, name: 'idx')]
fn index() {}

@[Flag(param: 'first', default_value: true); inline; Flag('second', false)]
fn flags() {}

@[Route('/d', count: 010, active: false)]
fn leading_zero() {}

fn main() {
	$for attr in index.attributes {
		$if attr is Route {
			println('route ${attr.path} ${attr.count} ${attr.active} ${attr.name} ${attr.arg}')
		} $else $if attr is Endpoint {
			println('endpoint ${attr.method} ${attr.name}')
		} $else {
			println('other ${attr.name} ${attr.arg}')
		}
	}
	mut got := []string{}
	$for attr in flags.attributes {
		$if attr is Flag {
			got << '${attr.param}/${attr.default_value}'
		} $else {
			got << attr.name
		}
	}
	println(got)
	$for attr in leading_zero.attributes {
		$if attr is Route && attr.has_arg {
			println(attr.count)
		}
	}
}

// { dg-output-file "attr-schema-1.out" }
