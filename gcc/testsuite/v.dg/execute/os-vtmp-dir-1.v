// os.vtmp_dir() gives the directory for the temporary files of V programs,
// which exists.
import os

fn main() {
	d := os.vtmp_dir()
	println(os.is_dir(d))
	println(os.getenv('VTMP') == d)
}

// { dg-do run }
// { dg-output-file "os-vtmp-dir-1.out" }
