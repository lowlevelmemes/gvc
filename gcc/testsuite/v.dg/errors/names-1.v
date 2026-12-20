// { dg-do compile }
// The names that declarations may have.

struct abc { // { dg-error "struct name 'abc' must begin with capital letter" }
	_lead int // { dg-error "field name '_lead' cannot start with '_'" }
	Cap   int // { dg-error "field name 'Cap' cannot contain uppercase letters, use snake_case instead" }
}

enum Color {
	red
	Green // { dg-error "field name 'Green' cannot contain uppercase letters, use snake_case instead" }
}

type num = int // { dg-error "type alias 'num' must begin with capital letter" }

type sum = int | string // { dg-error "sum type 'sum' must begin with capital letter" }

interface _Iface { // { dg-error "interface name '_Iface' must begin with capital letter" }
	_speak() // { dg-error "method name '_speak' cannot start with '_'" }
}

const aB = 5 // { dg-error "const names cannot contain uppercase letters, use snake_case instead" }

fn _lead() { // { dg-error "function name '_lead' cannot start with '_'" }
}

fn show_T_int(Arg int) { // { dg-error "function name 'show_T_int' cannot contain uppercase letters, use snake_case instead" }
	// { dg-error "parameter name must not begin with upper case letter .'Arg'." "" { target *-*-* } .-1 }
}

fn main() {
	_x := 5 // { dg-error "variable name '_x' cannot start with '_'" }
	println(_x)
	for aB2 in [1, 2] { // { dg-error "variable name 'aB2' cannot contain uppercase letters, use snake_case instead" }
		println(aB2)
	}
}
