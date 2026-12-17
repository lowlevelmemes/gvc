// @[deprecated_after] goes with @[deprecated], and the deprecated
// declarations of the module itself are reported too.
module main

@[deprecated_after: '2020-01-01'] // { dg-warning "'@\\\[deprecated_after\\\]' is only valid, in the presence of a '@\\\[deprecated\\\]' attribute" }
fn lone() {}

@[deprecated: 'use g']
fn f() {}

fn main() {
	lone()
	f() // { dg-warning "function 'f' has been deprecated; use g" }
}
