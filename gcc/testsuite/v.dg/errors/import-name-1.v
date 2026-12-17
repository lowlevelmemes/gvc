// As with the official V compiler, parameters and variables that := declares
// do not have the names of the modules that their file imports, nor that
// of their own module.
import strings

fn f(strings int) int { // { dg-error "duplicate of an import symbol 'strings'" }
	return strings
}

fn main() {
	mut sb := strings.new_builder(8)
	sb.write_string('x')
	strings := 3 // { dg-error "duplicate of an import symbol 'strings'" }
	main := 4 // { dg-error "duplicate of a module name 'main'" }
	// { dg-warning "shadows a function" "" { target *-*-* } .-1 }
	println(f(strings + main))
}
