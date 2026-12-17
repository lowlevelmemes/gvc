// As with the official V compiler, ? propagates an option and ! a result,
// out of a function that returns the same, or out of main, and a returned
// option is not propagated.
module main

fn opt() ?int {
	return 1
}

fn res() !int {
	return 1
}

fn opt_of_res() ?int {
	x := res()? // { dg-error "propagating a Result like an Option is deprecated, use 'res\\(\\)!' instead of 'res\\(\\)\\?'" }
	return x
}

fn res_of_opt() !int {
	x := opt()! // { dg-error "to propagate a Result, the call must also return a Result type" }
	y := opt()? // { dg-error "to propagate the Option call, 'res_of_opt' must return an Option" }
	return x + y
}

fn void_of_res() {
	_ := res()! // { dg-error "to propagate the Result call, 'void_of_res' must return a Result" }
}

fn returned() ?int {
	return opt()? // { dg-error "'\\?' is not needed, use 'return opt\\(\\)'" }
}

fn fine() !int {
	_ := res()!
	return res()!
}

fn main() {
	_ := opt()?
	_ := res()!
	_ := opt_of_res() or { 0 }
	_ := res_of_opt() or { 0 }
	void_of_res()
	_ := returned() or { 0 }
	_ := fine() or { 0 }
}
