// The attributes of the fields of a struct of another module name the
// schemas of that module, `Route` there being attrmod.Route, not the
// Route of the module that reflects on them.
module main

import attr_schema_mod_1.attrmod

@[attribute]
struct Route {
	path string
}

fn main() {
	$for field in attrmod.Box.fields {
		$for a in field.attributes {
			$if a is Route {
				$compile_error('the Route of main')
			}
			$if a is attrmod.Route {
				$if a.name != 'Route' {
					$compile_error('another attribute')
				}
			} $else {
				$compile_error('not attrmod.Route')
			}
		}
	}
}
