// The API of the strconv module that the official one has, as it has it:
// atof64 and its options, atof_quick, the formatting of numbers in fields,
// v_sprintf, f64_to_str_pad and the thousands separators.
module main

import strconv
import strings

fn bits(f f64) string {
	u := strconv.Float64u{
		f: f
	}
	return unsafe { u.u.hex() }
}

struct Lcg {
mut:
	s u64
}

fn (mut l Lcg) next() u64 {
	l.s = l.s * 6364136223846793005 + 1442695040888963407
	return l.s >> 33
}

fn main() {
	println('${strconv.single_plus_infinity} ${strconv.double_minus_zero} ${strconv.digits} ${strconv.c_ten} ${rune(strconv.c_dpoint)}')
	for s in ['', '0', '-0', '1', '+1.5', '1e10', '1_000.5', '1__0', '_1', '1_', '.5', '5.', '.', '-', '+',
		'1e', '1e+', '1e-5', '1E5', '1.5x', '  1', 'inf', '-Inf', 'INFINITY', '+infinity', 'nan', 'NaN',
		'-nan', 'infx', '1e400', '-1e400', '1e-400', '123456789012345678901234567890', '0.000000000000000000000000000123456789012345678901',
		'2.2250738585072011e-308', '4.9e-324', '1.7976931348623157e308', '1.7976931348623159e308',
		'9007199254740993', '0.1', '3.14159265358979323846264338327950288', '1e309', '12e308', '0e999', '1_0e1_0'] {
		r := strconv.atof64(s) or {
			println('atof64 ${s}: ${err}')
			continue
		}
		println('atof64 ${s}: ${r} ${bits(r)}')
		r2 := strconv.atof64(s + 'z', allow_extra_chars: true) or {
			println('  extra: ${err}')
			continue
		}
		println('  extra: ${bits(r2)}')
	}
	println(strconv.atof64('1e999', allow_overflow: true) or { 0 })
	println(strconv.atof64('-1e999', allow_overflow: true) or { 0 })
	mut l := Lcg{
		s: 42
	}
	for _ in 0 .. 400 {
		nd := int(l.next() % 25) + 1
		mut sb := strings.new_builder(40)
		if l.next() % 2 == 0 {
			sb.write_u8(`-`)
		}
		dp := int(l.next() % u64(nd + 1))
		for j in 0 .. nd {
			if j == dp {
				sb.write_u8(`.`)
			}
			sb.write_u8(u8(l.next() % 10) + `0`)
		}
		if l.next() % 2 == 0 {
			sb.write_string('e${int(l.next() % 600) - 300}')
		}
		s := sb.str()
		r := strconv.atof64(s) or {
			println('rnd ${s}: ${err}')
			continue
		}
		q := strconv.atof_quick(s)
		println('${s} ${bits(r)} ${bits(q)}')
	}
	for s in ['', '-', '   ', '0', '000', '-000', '12.5', '  -3.25e2', '1e308', '1e310', '1e-323', '1e-325', '1e-400',
		'inf', '-infinity', '1.2.3', '0x10', '7e+05', '.25'] {
		println('quick ${s}: ${bits(strconv.atof_quick(s))}')
	}
	for f in [0.0, -0.0, 1.0, 1.5, -2.25, 0.1, 123.456, 1e21, 1e-7, 9.995, 0.0005, 999999.5, 5e-324, 1.7976931348623157e308] {
		for prec in [0, 1, 2, 3, 6, 17, 25] {
			print('${strconv.f64_to_str_lnd1(f, prec)}|${strconv.f64_to_str_pad(f, prec)}|${strconv.f32_to_str_pad(f32(f), prec)}|')
			print(strconv.format_fl(f, len1: prec, positive: f >= 0) + '|')
			print(strconv.format_es(f, len1: prec, positive: f >= 0) + '|')
			mut sb := strings.new_builder(32)
			strconv.format_fl_sb(f, strconv.BF_param{ len1: prec, positive: f >= 0, len0: 12 }, mut sb)
			print(sb.str() + '|')
			print(strconv.format_fl_old(f, len1: prec, positive: f >= 0, rm_tail_zero: true) + '|')
			println(strconv.format_fl(f, len1: prec, positive: f >= 0, rm_tail_zero: true, len0: 15, pad_ch: `0`, sign_flag: true))
		}
	}
	for f in [strconv.atof64('inf') or { 0 }, strconv.atof64('-inf') or { 0 }, strconv.atof64('nan') or { 0 }] {
		println('${strconv.f64_to_str_lnd1(f, 2)} ${strconv.f64_to_str_pad(f, 2)} ${strconv.format_fl(f, len1: 2)} ${strconv.format_es(f, len1: 6)}')
		mut sb := strings.new_builder(32)
		strconv.format_fl_sb(f, strconv.BF_param{ len1: 3 }, mut sb)
		println(sb.str())
	}
	for al in [strconv.Align_text.right, .left, .center] {
		for pad in [` `, `0`, `*`] {
			for sf in [false, true] {
				for pos in [true, false] {
					p := strconv.BF_param{
						pad_ch:    pad
						len0:      9
						positive:  pos
						sign_flag: sf
						align:     al
						len1:      3
					}
					mut sb := strings.new_builder(32)
					strconv.format_dec_sb(1234, p, mut sb)
					sb.write_u8(`|`)
					strconv.format_str_sb('héé', p, mut sb)
					sb.write_u8(`|`)
					strconv.format_fl_sb(-3.14159, p, mut sb)
					println('${sb.str()}|${strconv.format_str('ab', p)}|${strconv.format_dec_old(0, p)}|${strconv.format_fl(2.5, p)}|${strconv.format_es(2.5, p)}|${strconv.format_fl_old(-2.5, p)}')
				}
			}
		}
	}
	x := 42
	y := -7
	f := 3.14159
	g := f32(2.5)
	s := 'héllo'
	b := u8(200)
	h := i16(-300)
	big := i64(-9223372036854775807)
	ub := u64(18446744073709551615)
	t := true
	unsafe {
		for fmt in ['%d', '%5d', '%-5d|', '%05d', '%+d', '% d', '%+05d', '%x', '%X', '%#x', '%#08x', '%o', '%#o', '%b', '%#b', '%u', '%c', '%i', '%3c|', '%5%', '%hd', '%hhd', '%hx', '%hhx', '%y', '%5.2y', '%ld', '%lu', '%lld', '%llx'] {
			println('${fmt} -> [${strconv.v_sprintf(fmt, x)}] [${strconv.v_sprintf(fmt, y)}] [${strconv.v_sprintf(fmt, b)}] [${strconv.v_sprintf(fmt, h)}]')
		}
		for fmt in ['%f', '%.2f', '%10.3f', '%-10.3f|', '%010.3f', '%+f', '% f', '%e', '%.3e', '%E', '%g', '%G', '%.3g', '%10g|', '%F', '%.0f', '%.0e', '%#f'] {
			println('${fmt} -> [${strconv.v_sprintf(fmt, f)}] [${strconv.v_sprintf(fmt, -f)}] [${strconv.v_sprintf(fmt, g)}] [${strconv.v_sprintf(fmt, 1e10)}] [${strconv.v_sprintf(fmt, 0.0)}] [${strconv.v_sprintf(fmt, 1e-7)}]')
		}
		for fmt in ['%s', '%10s|', '%-10s|', '%.2s', '%.*s', '%q', '%t', '%5t|'] {
			if fmt == '%.*s' {
				println('${fmt} -> [${strconv.v_sprintf(fmt, 3, s)}]')
			} else if fmt.ends_with('t|') || fmt == '%t' {
				println('${fmt} -> [${strconv.v_sprintf(fmt, t)}] [${strconv.v_sprintf(fmt, false)}]')
			} else {
				println('${fmt} -> [${strconv.v_sprintf(fmt, s)}]')
			}
		}
		println(strconv.v_sprintf('%ld %lu %llx', big, ub, ub))
		println(strconv.v_sprintf('a %d b %s c %5.1f d %c%c', 1, 'two', 3.25, `é`, 0x110000))
		println(strconv.v_sprintf('100%% sure %-%'))
		println(strconv.v_sprintf('trailing %'))
		println(strconv.v_sprintf('trailing %5'))
		println(strconv.v_sprintf('%-08d|% 08d|%+-8d|', 42, 42, 42))
		strconv.v_printf('printf %d %s\n', 7, 'ok')
	}
	for n in ['', '1', '123', '1234', '-1234567', '+12345.678', '1234567.89e10', '12a456', '0.12345', '1234.'] {
		println('${strconv.add_thousands_sep(n, ',')} ${strconv.add_thousands_sep(n, strconv.Separator{ integer: '.', decimal: ',' })} ${strconv.add_thousands_sep(n, strconv.Separator{ decimal: '' })} ${strconv.add_thousands_sep(n, '')}')
	}
	println(strconv.format_thousands(1234567, ','))
	println(strconv.format_thousands(-1234567, strconv.Separator{}))
	println(strconv.format_thousands(u8(255), ','))
	println(strconv.format_thousands(1234567.891, ','))
	println(strconv.format_thousands(f32(1234.5), strconv.Separator{ integer: "'", decimal: ',' }))
	println(strconv.format_thousands(1e22, ','))
	println(strconv.format_thousands(u64(18446744073709551615), '_'))
	pn := strconv.PrepNumber{
		negative: true
		exponent: 3
		mantissa: 42
	}
	println(pn)
	f32u := strconv.Float32u{
		f: 1.5
	}
	println(unsafe { f32u.u })
}

// { dg-do run }
// { dg-output-file "strconv-api-2.out" }
