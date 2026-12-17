// -Werror makes the shadowing warnings errors.
// { dg-options "-Werror" }
// { dg-prune-output "all warnings being treated as errors" }
const limit = 5

fn main() {
	limit := 2 // { dg-error "declaration of 'limit' shadows a constant" }
	eprintln(limit.str())
}
