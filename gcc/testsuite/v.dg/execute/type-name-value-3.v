// A constant named like a builtin type, as the deprecated `byte`, is the
// constant, as with the official compiler.
const byte = f64(8)

fn main() {
	println(sizeof(byte))
	println(byte)
}

// { dg-do run }
// { dg-output "8(\r\n|\n|\r)8\\\.0" }
