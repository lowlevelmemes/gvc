// Compile-time evaluation leaves no call in the program.
fn fibonacci(n int) int {
	if n < 2 {
		return n
	}
	return fibonacci(n - 1) + fibonacci(n - 2)
}

const answer = $comptime(fibonacci(20))

pub fn get() int {
	return answer + $comptime(fibonacci(10))
}

fn main() {}

// { dg-options "-O1" }
// { dg-final { scan-assembler "6820" } }
