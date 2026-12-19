// As with the official compiler, a lambda may leave out the last
// parameters of the function that it gives, and captures the variables
// that the branches of its if or match use, but not their own.
fn f1(g fn (int) int) int {
	return g(10)
}

fn f2(g fn (int, int) int) int {
	return g(10, 20)
}

fn main() {
	println(f1(|| 4))
	println(f2(|x| x + 4))
	k := 5
	println([1, 2].map(|x| if x > 1 { x + k } else { k }))
	println([1, 2, 3].map(|x| match x {
		1 { k * 10 }
		else { if x > 2 { y := k + x
			y } else { k } }
	}))
}

// { dg-output-file "lambda-omit-1.out" }
