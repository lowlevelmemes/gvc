// Generic functions are instantiated for each set of type arguments.
fn biggest[T](a []T) T {
	mut m := a[0]
	for x in a {
		if x > m {
			m = x
		}
	}
	return m
}

fn main() {
	println(biggest([3, 9, 2]))
	println(biggest(['b', 'z', 'a']))
	println(biggest([1.5, 0.5]))
}

// { dg-final { scan-assembler "main__biggest_T_v_int" } }
// { dg-final { scan-assembler "main__biggest_T_string" } }
// { dg-final { scan-assembler "main__biggest_T_f64" } }
