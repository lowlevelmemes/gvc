// { dg-do run }
// { dg-output-file "embed-bytes-1.out" }
// The bytes of an embedded file, as an array of their own.

const text = $embed_file('embed-bytes-1.txt')

fn main() {
	f := $embed_file('embed-bytes-1.txt')
	mut b := f.to_bytes()
	println(b.len)
	b[0] = `L`
	println(b.bytestr().split('\n')[0])
	println(f.to_string().split('\n')[0])
	println(text.to_bytes().len == text.len)
}
