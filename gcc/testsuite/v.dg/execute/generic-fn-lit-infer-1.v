// { dg-output-file "generic-fn-lit-infer-1.out" }
// Type parameters inferred from function literals.
type FN1 = fn (a int) int

type FN2 = fn (a int, b int) int

fn invoke[T](cb T) int {
	$match T {
		FN1 {
			return cb(1)
		}
		FN2 {
			return cb(1, 2)
		}
		$else {
			return 0
		}
	}
}

fn name_of[T](v T) string {
	return typeof(v).name
}

fn main() {
	println(invoke(fn (a int) int {
		return a
	}))
	println(invoke(fn (a int, b int) int {
		return a + b
	}))
	println(name_of(fn (s string) bool {
		return s.len > 0
	}))
}
