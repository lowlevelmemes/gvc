// The functions of the strconv module that the official one has, as it
// has them.
module main

import strconv

fn main() {
	quotes()
	parses()
	convs()
}

fn quotes() {
	strs := ['', 'hello', 'a"b', "it's", 'tab\there', 'nl\nx', 'bs\\', 'del\x7f', 'ctl\x01\x1b', 'é ü ☺', '\xff\xfe', 'bom\ufeff', 'nbsp\u00a0 \u3000', 'soft\u00ad', '😀', '\u2028', '`back`', 'a\rb', 'emoji\U0001F600', 'privé\U000e0001']
	for s in strs {
		println('${strconv.quote(s)} ${strconv.quote_to_ascii(s)} ${strconv.quote_to_graphic(s)} ${strconv.can_backquote(s)}')
		mut d := []u8{}
		strconv.append_quote(mut d, s)
		strconv.append_quote_to_ascii(mut d, s)
		println(d.bytestr())
		println(strconv.unquote(strconv.quote(s)) or { 'ERR' } == s)
	}
	for r in [`a`, `'`, `"`, `\\`, `\n`, `\x00`, `é`, `☺`, rune(0xd800), rune(0x110000), rune(0xa0), rune(0x7f), rune(0x1f600), rune(-1)] {
		println('${strconv.quote_rune(r)} ${strconv.quote_rune_to_ascii(r)} ${strconv.quote_rune_to_graphic(r)} ${strconv.is_print(r)} ${strconv.is_graphic(r)}')
		mut d := []u8{}
		strconv.append_quote_rune(mut d, r)
		strconv.append_quote_rune_to_ascii(mut d, r)
		strconv.append_quote_rune_to_graphic(mut d, r)
		println(d.bytestr())
	}
	lits := ['"abc"', "'a'", "'ab'", '"a\\nb"', '`raw\\n`', '"\\x41\\u00e9\\U0001F600\\101"', '"\\400"', '"\\q"', '"unterminated', '"a"rest', "'\\''", '"\\\'"', "'\"'", '"\\ud800"', '``', '"', "''", "'é'", '"\xff"', '"tab\t"', '"nl\n"', '`cr\r\nx`', '"\\xff"']
	for l in lits {
		// Carriage returns are shown escaped, which git am keeps.
		println('${l}: [${strconv.unquote(l) or { 'ERR ' + err.msg() }}] [${strconv.quoted_prefix(l) or { 'ERR' }}]'.replace('\r',
			'\\r'))
	}
	for s in ['abc', '\\n', '\\x41z', '\\u00e9', '\\U0001F600', '\\101', '\\8', "\\'", '\\"', 'é', '"', "'", '\\', '\\xg0'] {
		for q in [u8(`"`), `'`, 0] {
			res := strconv.unquote_char(s, q) or {
				print('ERR ')
				continue
			}
			print('${u32(res.value)}/${res.multibyte}/${res.tail} ')
		}
		println('')
	}
}


fn parses() {
	strs := ['017', '08', '0x_ff', '1__0', '256', '-129', '2147483648', '-9223372036854775808', '18446744073709551616', '1z', '', '+']
	for s in strs {
		mut line := '${s}:'
		for base in [0, 10, 16] {
			for bits in [0, 8, 64] {
				line += ' ${strconv.parse_uint(s, base, bits) or { u64(1234) }}/${strconv.parse_int(s, base, bits) or { i64(-1234) }}'
			}
		}
		println(line)
		a, b := strconv.common_parse_uint2(s, 0, 0)
		println('${a} ${b} ${strconv.common_parse_int(s, 10, 8, false, false) or { i64(-7) }} ${strconv.common_parse_int(s, 10, 8, true, true) or { i64(-8) }}')
		strconv.parse_uint(s, 10, 8) or { println(err.msg()) }
		strconv.parse_int(s, 16, 8) or { println(err.msg()) }
		strconv.common_parse_int(s, 0, 16, true, true) or { println(err.msg()) }
		println('${strconv.atoi(s) or { -11 }} ${strconv.atoi8(s) or { -12 }} ${strconv.atoi16(s) or { -13 }} ${strconv.atoi32(s) or { -14 }} ${strconv.atoi64(s) or { -15 }} ${strconv.atou(s) or { 16 }}')
		strconv.atoi(s) or { println(err.msg()) }
		strconv.atoi64(s) or { println(err.msg()) }
		strconv.atou(s) or { println(err.msg()) }
	}
}


fn convs() {
	for s in ['0', '255', '256', '+12', '-1', '', '+', '1_000', '_1', '1__0', '12a', '65535', '65536', '4294967295', '4294967296', '18446744073709551615', '18446744073709551616'] {
		println('${s}: ${strconv.atou8(s) or { u8(1) }} ${strconv.atou16(s) or { u16(2) }} ${strconv.atou32(s) or { u32(3) }} ${strconv.atou64(s) or { u64(4) }}')
		strconv.atou8(s) or { println(err.msg()) }
	}
	for s in ['1', 't', 'TRUE', 'yes', 'False', '0', ''] {
		println('${strconv.parse_bool(s) or { false }} ${strconv.format_bool(s.len > 1)}')
		strconv.parse_bool(s) or { println(err.msg()) }
	}
	for n in [u64(0), 9, 10, 99, 100, 12345678901234567890] {
		mut buf := []u8{len: 25}
		k := strconv.write_dec_u(n, mut buf)
		println('${strconv.dec_digits(n)} ${k} ${buf[..k].bytestr()}')
	}
	for n in [i64(0), -1, -9223372036854775807 - 1, 42] {
		mut buf := []u8{len: 25}
		k := strconv.write_dec(n, mut buf)
		mut small := []u8{len: 2}
		println('${k} ${buf[..k].bytestr()} ${strconv.write_dec(n, mut small)}')
	}
	for s in ['1.2300', '-0.000', '100', '1.500e+10', 'x1.0100y', '+3.000', '1.', '0.10200'] {
		println('${s} -> ${strconv.remove_tail_zeros(s)}')
	}
	for f in [34.7, 1.0, 0.0, -0.5, 1e20, 1.5e-5, 123.456, 1e-10, 2.5e15, 1.7976931348623157e308] {
		println('${strconv.f64_to_str_l_with_dot(f)} ${strconv.f32_to_str_l_with_dot(f32(f))} ${strconv.ftoa_long_64(f)} ${strconv.f64_to_str(f, 18)} ${strconv.fxx_to_str_l_parse('1.25e+03')} ${strconv.fxx_to_str_l_parse('-2.5e-03')}')
	}
	more()
}

fn more() {
	for f in [34.7, 1.0, 0.0, -0.0, -0.5, 1e20, 1.5e-5, 123.456, 9.96, 9.999999, 0.15, 2.675, 1e-310, 5e-324, 1.7976931348623157e308, 1e100, 3.14159265358979, 12345.678] {
		println('${strconv.f64_to_str(f, 0)} ${strconv.f64_to_str(f, 1)} ${strconv.f64_to_str(f, 3)} ${strconv.f64_to_str(f, 17)} ${strconv.ftoa_64(f)} ${strconv.ftoa_32(f32(f))} ${strconv.f32_to_str(f32(f), 2)} ${strconv.f64_to_str_l(f)} ${strconv.f32_to_str_l(f32(f))}')
	}
}


// { dg-do run }
// { dg-output-file "strconv-api-1.out" }
