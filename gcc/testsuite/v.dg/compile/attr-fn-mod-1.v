// `$for attr in mod.fn.attributes` iterates the attributes of a function
// of an imported module, whose schemas are those of that module.
// { dg-final { scan-assembler "\"route-attr-xyzzy\"" } }
// { dg-final { scan-assembler "\"plain-attr-xyzzy\"" } }
module main

import attr_fn_mod_1.fnmod

@[attribute]
struct Route {
	path string
}

fn main() {
	$for attr in fnmod.tagged.attributes {
		$if attr is Route {
			$compile_error('the Route of main')
		}
		$if attr is fnmod.Route {
			println('${attr.path}:${attr.count}')
		} $else {
			$compile_error('not fnmod.Route')
		}
	}
	$for attr in fnmod.plain.attributes {
		println('${attr.name}=${attr.arg}')
	}
}
