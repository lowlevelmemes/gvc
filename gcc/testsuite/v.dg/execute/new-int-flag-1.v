// As with the official compiler, `$if new_int ?` holds where int is 64
// bits wide.
module main

fn main() {
	$if new_int ? {
		println(sizeof(int) == 8)
	} $else {
		println(sizeof(int) == 4)
	}
}

// { dg-do run }
// { dg-output "true" }
