// A time whose year C has no room for is formatted as an empty string.
// { dg-do run }

import time

fn main() {
	assert time.unix(0).strftime('%Y-%m-%d %Z').starts_with('1970-01-01')
	for s in [max_i64, min_i64, max_i64 / 2] {
		assert time.unix(s).strftime('%Z %a %Y').len < 100
	}
}
