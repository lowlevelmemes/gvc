// As with the official compiler, a function that returns an option of
// several values returns none when all the values it returns are none.
fn f(k int) ?(?int, ?int) {
	if k == 0 {
		return none, none
	}
	if k == 1 {
		return none, 5
	}
	return 5, none
}

fn main() {
	for k in 0 .. 3 {
		if a, b := f(k) {
			println('${k}: ${a} ${b}')
		} else {
			println('${k}: none')
		}
	}
}

// { dg-do run }
// { dg-output "0: none(\r\n|\n|\r)1: Option\\(none\\) Option\\(5\\)(\r\n|\n|\r)2: Option\\(5\\) Option\\(none\\)" }
