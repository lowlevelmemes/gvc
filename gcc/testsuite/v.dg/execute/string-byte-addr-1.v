// As with the official compiler, `&s[i]` is the address of a byte of the
// string S, to read it through, also with an index of 128 bits or of an
// alias of a string.
type IndexedText = string

fn main() {
	text := IndexedText('abc')
	pointer := &text[1]
	println(*pointer)
	for i in 0 .. text.len {
		byte_pointer := &text[i]
		print('${*byte_pointer} ')
	}
	println('')
	plain := 'xyz'
	signed := i128(1)
	unsigned := u128(2)
	println(*(&plain[signed]))
	println(*(&plain[unsigned]))
}

// { dg-output-file "string-byte-addr-1.out" }
