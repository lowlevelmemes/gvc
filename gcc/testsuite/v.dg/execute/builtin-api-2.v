// More functions and methods of the builtin module that the official one
// has, as it has them: float formatting, graphemes, sorting, wide strings,
// raw strings and memory, and weak references.
module main

fn main() {
	for x in [0.0, -0.0, 1.5, 123456.789, 1e6, 1e-5, 0.0001, -2.5e-10, 3.0, 1.0 / 3.0, 1e300] {
		println('${x.strg()} ${x.strsci(3)} ${x.strsci(0)} ${x.strsci(30)} ${x.strlong()}')
	}
	for y in [f32(0.0), 1.5, 123456.7, 1e-5, 2.0 / 3.0, 3.4e38] {
		println('${y.strg()} ${y.strsci(3)} ${y.strsci(20)} ${y.strlong()}')
	}
	for s in ['', 'abc', 'e\u0301te\u0301', '🇫🇷🇩🇪x', '👨‍👩‍👧‍👦!', '\r\na', '한국어', 'ｗｉｄｅ', 'a\u200db'] {
		// Carriage returns are shown escaped, which git am keeps.
		println('${s.graphemes().len} ${s.graphemes()} ${utf8_str_visible_length(s)}'.replace('\r',
			'\\r'))
	}
	mut names := ['b', 'A', 'c', 'aa', 'B']
	names.sort_ignore_case()
	println(names)
	names.sort_by_len()
	println(names)
	w := 'héllo wörld'.to_wide()
	println(unsafe { string_from_wide(w) })
	println(unsafe { string_from_wide2(w, 3) })
	println(unsafe { wide_to_ansi(w) })
	println(string_to_ansi_not_null_terminated('aé'))
	b := 'bytes'.bytes()
	println(unsafe { reuse_data_as_string(b) })
	println(unsafe { reuse_string_as_data('abc') })
	p := c'literal'
	println(unsafe { p.vstring_literal() })
	println(unsafe { p.vstring_literal_with_len(3) })
	bp := &u8(c'bytes')
	println(unsafe { bp.vstring_literal() })
	println(unsafe { vcalloc_heap(0) == nil })
	h := unsafe { vcalloc_heap(16) }
	println(unsafe { h[3] })
	unsafe { vfree_heap(h) }
	src := [u8(1), 2, 3, 4]
	d := unsafe { memdup_align(src.data, 4, 64) }
	println(u64(d) % 64 == 0)
	println(unsafe { (&u8(d))[2] })
	mut m := {
		'a': 1
		'b': 2
	}
	mut m2 := map[string]int{}
	unsafe { map_clone_sharing_keys(&m2, &m) }
	m['a'] = 5
	println('${m2} ${m}')
	println(vcurrent_hash() != '')
	owr := unsafe { gc_weak_reference(voidptr(&m2)) }
	if wr := owr {
		_ = wr.get()
	}
	println('done')
}

// { dg-do run }
// { dg-output-file "builtin-api-2.out" }
