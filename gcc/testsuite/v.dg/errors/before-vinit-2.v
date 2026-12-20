// What @[before_vinit] code calls in other modules, the globals of a module
// that an init() function may set, goto before the call that initializes
// the run time, and the glue functions that panics call.
module main

import bvinit

fn C._vinit_caller()

@[before_vinit]
fn entry() {
	mut l := bvinit.Lock.new()
	l.acquire()
	l.release() // { dg-error "cannot call 'bvinit.Lock.release', which is not" }
	_ := bvinit.setup // { dg-error "global 'setup', which the 'init\\(\\)' function of its module may set" }
	if bvinit.plain > 5 { // { dg-error "global 'plain', which the 'init\\(\\)' function" }
		unsafe {
			goto done // { dg-error "'goto' cannot be used before the call" }
		}
	}
	C._vinit_caller()
	l.release()
	_ := bvinit.setup
	println('initialized')
	done:
}

@[export: '__v_glue_write'; unsafe]
fn glue_write(fd i32, buf voidptr, len u64) { // { dg-error "'glue_write', which is exported as '__v_glue_write', must be" }
}

fn main() {
	entry()
}
