// `$for attr in method.attributes` and `$for attr in field.attributes`
// iterate the attributes of the method or field that an outer `$for`
// binds, as with the official compiler.
module main

struct App {
	id   int    @[primary]
	name string @[json: 'n'; required]
}

@['GET /users/:id']
fn (app &App) get_user() {}

@['POST /users']
fn (app &App) post_user() {}

fn main() {
	mut routes := []string{}
	$for method in App.methods {
		$for attr in method.attributes {
			println('${method.name} ${attr.name}')
			$if attr.name.all_before(' ').to_lower() == 'get' {
				routes << method.name
			}
		}
	}
	println(routes)
	$for field in App.fields {
		$for attr in field.attributes {
			println('${field.name}: ${attr.name} ${attr.has_arg} ${attr.arg}')
		}
	}
}

// { dg-do run }
// { dg-output-file "comptime-member-attrs-1.out" }
