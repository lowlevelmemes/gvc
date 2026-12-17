// The functions and methods of the builtin module that the official one has,
// as it has them.
module main

fn main() {
	strs := ['', 'Hello World', 'XMLHttpRequest', 'getHTTPResponseCode', 'iOS13Device', 'a_B', 'é ü', '-0x1f', '+0o17', '017', '08', '1_000', '0x_ff', '-128', '-129', '18446744073709551616', '  indented\n    more\n  ', '\tTab\tbed', 'a,b;c d', 'xyz{0}{1}{{}}{9}{x}{}', 'f[ab]?.txt']
	for s in strs {
		println('== ${s}')
		println('${s.is_pure_ascii()} ${s.is_ascii()} ${s.is_identifier()} ${s.is_blank()} ${s.indent_width()} ${s.starts_with_capital()} ${s.is_title()} ${s.is_hex()} ${s.is_oct()} ${s.is_bin()}')
		println('${s.contains_only('abc ')} ${s.contains_only('')} ${s.to_lower_ascii()} ${s.to_upper_ascii()} ${s.before('l')} ${s.before('')} ${s.after('l')} ${s.after_char(`o`)}')
		println('${s.substr_or(1, 3, 'FB')} ${s.substr_or(0, max_int, 'FB')} ${s.substr_with_check(1, 2) or { 'ERR ' + err.msg() }}')
		println('${s.replace_char(`l`, `L`, 3)} ${s.normalize_tabs(2)}|${s.expand_tabs(4)}|')
		println(s.format('A', 'B'))
		println('${s.rpad('-', 2)} ${s.lpad('-', 2)} ${s.rfill(`*`, 6)} ${s.lfill(`é`, 6)} ${s.hex()}')
		println('${s.split_n(' ', 2)} ${s.split_by_space()} ${s.rsplit(' ')} ${s.rsplit('')} ${s.rsplit_nth(' ', 2)} ${s.rsplit_any(' ,;')} ${s.rsplit_any('')}')
		println('[${s.trim_indent()}]')
		println('${s.match_glob('*.v')} ${s.match_glob('f[ab]?.txt')} ${s.match_glob('*l*')} ${s.match_glob('[^H]*')}')
		println('${s.camel_to_snake()} ${s.snake_to_camel()} ${s.utf32_code()}')
		mut runes := []rune{}
		for r in s.runes_iterator() {
			runes << r
		}
		println(runes)
		println(s.u8_array())
		println('${s.parse_uint(0, 0) or { u64(7) }} ${s.parse_uint(0, 8) or { u64(8) }} ${s.parse_uint(16, 64) or { u64(9) }}')
		println('${s.parse_int(0, 0) or { i64(-7) }} ${s.parse_int(10, 8) or { i64(-8) }} ${s.parse_int(0, 64) or { i64(-9) }}')
		s.parse_uint(10, 8) or { println(err.msg()) }
		s.parse_int(0, 8) or { println(err.msg()) }
	}
	println(['a', 'b'].join_lines())
	println('|${' a\n  |b\n  |c\n   '.strip_margin_custom(`|`)}|')
	println('|${'x|y\n  # b\nno margin\n  #c\n \n'.strip_margin_custom(`#`)}|')
	// Carriage returns are shown escaped, which git am keeps.
	println('|${'abc\r\n  |de\r\n'.strip_margin_custom(`|`)}|'.replace('\r', '\\r'))
	println('${int_min(3, -4)} ${int_max(3, -4)} ${f32_abs(-1.5)} ${f64_abs(-2.25)} ${f32_min(1, 2)} ${f64_max(1, 2)}')
	println('${f64(0.1 + 0.2).eq_epsilon(0.3)} ${f32(1e9).eq_epsilon(1e9 + 1)} ${f64(1).eq_epsilon(1.001)}')
	println('${u8(`x`).repeat(3)} ${`é`.repeat(2)} ${u8(`x`).repeat(0)}')
	for r in [`a`, `z`, `é`, `ǆ`, `ǅ`, `Ǆ`, `ǉ`, `ǳ`, `ß`, `1`] {
		print('${r.to_title()} ${r.hex()} ')
	}
	println('')
	println('${char(65).hex()} ${int(255).hex2()} ${ptr_str(voidptr(0x1234))}')
	for b in [u8(0), 7, 8, 9, 10, 11, 12, 13, 27, 32, 65, 126, 127, 200] {
		print(b.str_escaped() + ' ')
	}
	println('')
	for b in [u8(0x41), 0x80, 0xc3, 0xdf, 0xe2, 0xef, 0xf0, 0xff] {
		print('${utf8_char_len(b)} ')
	}
	println('')
	for c in [u32(0x41), 0xe9, 0x20ac, 0x1f600, 0xd800, 0x110000] {
		print('${utf32_to_str(c).bytes()} ')
	}
	println('')
	for bs in [[u8(0x41)], [u8(0xc3), 0xa9], [u8(0xe2), 0x82, 0xac], [u8(0xf0), 0x9f, 0x98, 0x80], []u8{}, [u8(1), 2, 3, 4, 5]] {
		print('${u32(bs.utf8_to_utf32() or { rune(-1) })} ${u32(bs.byterune() or { rune(-2) })} ')
	}
	println('')
	println('${utf8_str_len('héllo')} ${c_error_number_str(2).len > 0} ${v_getpid() > 0}')
	b := unsafe { malloc_uncollectable(16) }
	println(b != unsafe { nil })
	unsafe {
		p := memdup_noscan('abc'.str, 3)
		println(tos(&u8(p), 3))
		s := 'xyz\0'
		println(tos4(s.str))
		println(tos5(&char(s.str)))
		println(vstrlen(s.str))
	}
	println(gc_memory_use() >= 0)
	println(gc_heap_usage().heap_size >= 0)
	gc_collect()
	flush_stdout()
	print_character(`!`)
	invalid()
	println('')
}

fn invalid() {
	for s in ['\xff', '\xc3', '\xc3(', '\xe0\x80\x80', '\xed\xa0\x80', '\xf4\x90\x80\x80', 'a\xffb', '\xc0\xaf', 'é\xe2\x82'] {
		mut rs := []rune{}
		for r in s.runes_iterator() {
			rs << r
		}
		println('${rs} ${s.utf32_code()} ${s.bytes().utf8_to_utf32() or { rune(-1) }} ${s.rsplit('').len} ${s.rsplit_any('b').len}')
	}
}

// { dg-do run }
// { dg-output-file "builtin-api-1.out" }
