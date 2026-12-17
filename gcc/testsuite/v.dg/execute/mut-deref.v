// Dereferencing a mut parameter gives the caller's value that it refers to.
struct Dirent {
mut:
	ino u64
}

fn read_dir(mut buf Dirent, list []Dirent) {
	unsafe {
		*buf = list[1]
	}
}

fn main() {
	mut d := Dirent{}
	read_dir(mut d, [Dirent{
		ino: 3
	}, Dirent{
		ino: 9
	}])
	println(d.ino)
}

// { dg-do run }
// { dg-output-file "mut-deref.out" }
