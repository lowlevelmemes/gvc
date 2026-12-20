// What is exported by the name of a function of the C library or of the run
// time replaces it in the whole program.
@[export: 'malloc']
fn my_malloc(n int) voidptr { // { dg-error "exporting 'malloc' replaces that of the C library or of the V run time in the whole program" }
	return voidptr(n)
}

@[export: '__v_panic']
fn my_panic() { // { dg-error "exporting '__v_panic' replaces" }
}

@[export: 'free']
@[unsafe]
fn my_free(p voidptr) {
}

@[export: 'my_own_name']
fn my_own() int {
	return 5
}

fn main() {
	println(my_own())
}
