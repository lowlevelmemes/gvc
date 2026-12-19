// As with the official compiler, a function literal without a result
// where a function of a result without a payload is expected is one,
// which succeeds when it returns.
@[heap]
struct Target {
mut:
	hits int
}

type ResultCallback = fn (mut target Target) !

fn run(mut target Target, callback ResultCallback) ! {
	callback(mut target)!
}

fn main() {
	step := 7
	mut target := &Target{}
	for _ in 0 .. 3 {
		run(mut target, fn [step] (mut target Target) {
			target.hits += step
		}) or { println('failed: ${err}') }
	}
	println(target.hits)
}

// { dg-output-file "void-lit-result-cb-1.out" }
