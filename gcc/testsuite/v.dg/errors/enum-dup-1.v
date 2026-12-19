// { dg-do compile }

enum Kind {
	none
	@none
	other
	other // { dg-error "duplicate enum field name 'other'" }
	@none // { dg-error "duplicate enum field name 'none'" }
}

fn main() {
	println(Kind.other)
}
