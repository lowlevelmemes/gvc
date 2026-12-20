// A precision of more digits than the buffer that formats floats has.
// { dg-do run }

import math

fn main() {
	x := 1.5
	s := '${x:.3000f}'
	assert s.len == 3002
	assert s.starts_with('1.5000')
	assert s[2..] == '5' + '0'.repeat(2999)
	t := '${x:.2000e}'
	assert t.starts_with('1.5000') && t.ends_with('e+00')
	assert t.len == 2006
	assert '${math.max_f64:.1200f}'.len == 309 + 1 + 1200
	assert '${-x:5000.2f}'.len == 5000
}
