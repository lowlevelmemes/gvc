// Modules importing each other in a cycle are an error by default.
module main

import cycx // { dg-message "allows modules to import each other" "" { target *-*-* } 0 }

fn main() {
	cycx.f()
}

// { dg-error "import cycle detected involving module 'cycx'" "" { target *-*-* } 0 }
