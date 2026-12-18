// See panic-index-unsigned-1.v.
module main

fn main() {
	s := 'ab'
	i := u64(18446744073709551615)
	_ = s[i]
}

// { dg-do run }
// { dg-shouldfail "index" }
// { dg-output "V panic: string index out of range\\(idx,s.len\\): 18446744073709551615, 2" }
