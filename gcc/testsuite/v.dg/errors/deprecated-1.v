// As with the official V compiler, uses of what @[deprecated] marks in
// another module are reported: with a warning, an error once the date of
// @[deprecated_after] has come, and a note before it.
module main

import depmod
import depold // { dg-warning "module 'depold' has been deprecated; use depmod" }

fn main() {
	depmod.f() // { dg-warning "function 'f' has been deprecated; use g" }
	depmod.f_plain() // { dg-warning "function 'f_plain' has been deprecated" }
	depmod.f_past() // { dg-error "function 'f_past' has been deprecated since 2020-01-01; past" }
	depmod.f_future() // { dg-message "function 'f_future' will be deprecated after 2999-01-01, and will become an error after 2999-06-30; future" }
	depmod.f_call() // { dg-warning "function 'f_call' has been deprecated; call style" }
	s := depmod.S{
		a: 1
		d: 2 // { dg-warning "field 'd' has been deprecated; use a" }
	}
	_ = s.d // { dg-warning "field 'd' has been deprecated; use a" }
	_ = depmod.OldS{} // { dg-warning "struct 'depmod.OldS' has been deprecated; use S" }
	s.old_m() // { dg-warning "method 'S.old_m' has been deprecated; use m" }
	_ = depmod.S.old_new() // { dg-warning "function 'S.old_new' has been deprecated; use S.make" }
	_ = depmod.c // { dg-warning "const 'depmod.c' has been deprecated; use c2" }
	depold.x()
}
