// method.location is the file, the line and the column of the method's
// name, counted from 0.
struct Test {}

fn (t Test) a() int {
	return 1
}

pub fn (mut t Test) bb() {}

fn main() {
	$for m in Test.methods {
		loc := m.location.all_after_last('/')
		println('${m.name} ${loc}')
	}
}

// { dg-output-file "reflect-location-1.out" }
