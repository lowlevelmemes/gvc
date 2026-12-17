// The API of the time module that the official one has, as it has it: the
// parsing and formatting of dates, HTTP dates, locations of TZif data and
// POSIX rules, strftime, JSON, timers and tickers.
module main

import time

fn show(t time.Time) string {
	z := if zz := t.zone() { '${zz.offset}' } else { 'nozone' }
	return '${t.year}-${t.month}-${t.day} ${t.hour}:${t.minute}:${t.second}.${t.nanosecond} unix=${t.unix()} local=${t.is_local} zone=${z} rfc=${t.format_rfc3339_nano()}'
}

fn be32(v i64) []u8 {
	return [u8(v >> 24), u8(v >> 16), u8(v >> 8), u8(v)]
}

fn be64(v i64) []u8 {
	mut b := []u8{}
	for i := 7; i >= 0; i-- {
		b << u8(v >> (i * 8))
	}
	return b
}

// tzif returns TZif data of version 2 with two transitions in 2024, to
// CEST and back to CET, and the POSIX rule `footer` after them.
fn tzif(footer string) []u8 {
	times := [i64(1711846800), 1729990800]
	mut d := []u8{}
	for size in [4, 8] {
		d << 'TZif2'.bytes()
		d << []u8{len: 15}
		for n in [0, 0, 0, 2, 2, 9] {
			d << be32(n)
		}
		for t in times {
			d << if size == 4 { be32(t) } else { be64(t) }
		}
		d << [u8(1), 0]
		d << be32(3600)
		d << [u8(0), 0]
		d << be32(7200)
		d << [u8(1), 4]
		d << 'CET'.bytes()
		d << 0
		d << 'CEST'.bytes()
		d << 0
	}
	d << '\n${footer}\n'.bytes()
	return d
}

fn main() {
	c1 := time.absolute_zero_year
	c2 := time.days_per_400_years
	c3 := time.days_per_100_years
	c4 := time.days_per_4_years
	c5 := time.days_before
	c6 := time.http_date_len
	println('${c1} ${c2} ${c3} ${c4} ${c5} ${c6}')
	for s in ['2024-07-15T18:30:45.123-05:00', '2024-07-15T18:30:45Z', '2024-07-15 18:30:45+00:00', '2024-07-15t18:30:45.5z',
		'2024-07-15T18:30:45.123456789+05:30', '2024-07-15', '2024-07-15T18:30', '10:20:30', '', '2024-13-01T00:00:00Z',
		'2024-02-30T00:00:00Z', '2024-07-15T18:30:45.Z', '2024-07-15T18:30:45+0500', '2024-07-15T25:30:45Z', '2024-07-15X18:30:45Z',
		'2024-07-15T18:30:45+24:00'] {
		t := time.parse_rfc3339(s) or {
			println('rfc3339 ${s}: ERR ${err}')
			continue
		}
		println('rfc3339 ${s}: ${show(t)}')
	}
	for s in ['2024-07-15T18:30:45.123-05:00', '2024-07-15T18:30:45Z', '2024-07-15', '2024-07-15 18:30:45', '2024-07-15T18:30:45.5',
		'2024-07-15T18:30:45+02:00', '2024-7-5T1:2:3Z', '20240715', '2024-07-15x', '', ' 2024-07-15', '2024-07-15T18:30:45.123456789Z',
		'2024-07-15T18:30:45.1234567891Z', '10000-01-01', '2024-07-15T18:30:45-25:00', '2024-07-15 18:30:45 extra'] {
		t := time.parse_iso8601(s) or {
			println('iso8601 ${s}: ERR ${err}')
			continue
		}
		println('iso8601 ${s}: ${show(t)}')
	}
	for s in ['2024-07-15 18:30:45', '2024-07-15T18:30:45', '2024-7-15 1:2:3', '', 'x-y-z 1:2:3', '2024-02-30 00:00:00', '99999-01-01 00:00:00',
		'2024-07-15 24:00:00'] {
		t := time.parse(s) or {
			println('parse ${s}: ERR ${err}')
			continue
		}
		println('parse ${s}: ${show(t)}')
	}
	for p in [['2024-07-15 18:30:45', 'YYYY-MM-DD HH:mm:ss'], ['15 Jul 2024', 'DD MMM YYYY'], ['July 5, 2024', 'MMMM D, YYYY'],
		['Monday 5 Feb 24', 'dddd D MMM YY'], ['05:07 PM', 'hh:mm A'], ['5:7:9 am', 'h:m:s a'], ['31 Apr 2024', 'DD MMM YYYY'],
		['29 Feb 2023', 'DD MMM YYYY'], ['2024-07-15x', 'YYYY-MM-DD'], ['2024-7-15', 'YYYY-MM-DD'], ['13:00 PM', 'HH:mm A'],
		['Mo 2024', 'dd YYYY'], ['Tue', 'ddd'], ['3 2024', 'd YYYY'], ['', 'YYYY'], ['2024', '']] {
		t := time.parse_format(p[0], p[1]) or {
			println('format ${p}: ERR ${err}')
			continue
		}
		println('format ${p}: ${show(t)}')
	}
	for s in ['Sun, 06 Nov 1994 08:49:37 GMT', 'Sunday, 06-Nov-94 08:49:37 GMT', 'Sun Nov  6 08:49:37 1994', 'Sun, 06 Nov 1994', '',
		'Wednesday, 29-Feb-00 12:00:00 GMT'] {
		t := time.parse_rfc2616(s) or {
			println('rfc2616 ${s}: ERR ${err}')
			continue
		}
		t2 := time.parse_http_header_string(s) or { time.Time{} }
		println('rfc2616 ${s}: ${show(t)} ${show(t2)}')
	}
	for s in ['Sun, 06 Nov 1994 08:49:37 GMT', 'Sun, 06 Nov 1994 08:49:37 +0100', '6 Nov 94 08:49 EST', 'Mon, 06 Nov 1994 08:49:37 GMT',
		'06 Nov 1994 08:49:37 -0230 (comment (nested))', '06 Nov 1994 08:49:37 Z', '06 Nov 1994 08:49:37 J', '6 Foo 1994 08:49', '',
		'06 Nov 1994 08:49:37 GMT extra', '06 Nov 1994 25:49:37', 'Sun, 06 Nov 1899 08:49:37', '06 Nov 1994 08:49:37 (unbalanced'] {
		t := time.parse_rfc2822(s) or {
			println('rfc2822 ${s}: ERR ${err}')
			continue
		}
		println('rfc2822 ${s}: ${show(t)}')
	}
	t := time.new(year: 2024, month: 7, day: 5, hour: 13, minute: 4, second: 9, nanosecond: 123456789)
	for d in [time.FormatDelimiter.dot, .hyphen, .slash, .space, .no_delimiter] {
		for f in [time.FormatDate.ddmmyy, .ddmmyyyy, .mmddyy, .mmddyyyy, .mmmd, .mmmdd, .mmmddyy, .mmmddyyyy, .no_date, .yyyymmdd, .yymmdd] {
			print('${t.get_fmt_date_str(d, f)}|')
		}
		println('')
	}
	for f in [time.FormatTime.hhmm12, .hhmm24, .hhmmss12, .hhmmss24, .hhmmss24_milli, .hhmmss24_micro, .hhmmss24_nano, .no_time] {
		println('${t.get_fmt_time_str(f)}|${t.get_fmt_str(.slash, f, .yyyymmdd)}|${t.get_fmt_str(.slash, f, .no_date)}')
	}
	println(t.http_header_string())
	println(time.new(year: 2024, month: 7, day: 5, is_local: true).http_header_string())
	mut hb := []u8{}
	t.push_to_http_header(mut hb)
	println(hb.bytestr())
	mut buf := [29]u8{}
	unsafe {
		t.write_http_header(&buf[0], 29) or { println(err) }
		t.write_http_header(&buf[0], 28) or { println(err) }
	}
	println(buf[..].bytestr())
	unsafe {
		time.update_http_header(&buf[0], 29, t.unix(), t.unix() + 3671) or { println(err) }
	}
	println(buf[..].bytestr())
	unsafe {
		time.update_http_header(&buf[0], 29, t.unix(), t.unix() + 86400) or { println(err) }
	}
	println(buf[..].bytestr())
	println(t.debug())
	println(time.Time{}.is_zero())
	println(time.Time{ is_local: true }.is_zero())
	u := time.unix(1720000000)
	println(u.add(time.hour * 3).debug())
	println('${u.is_utc()}')
	time.register_zoneinfo_loader(fn (name string) ![]u8 {
		return match name {
			'Test/Paris' { tzif('CET-1CEST,M3.5.0,M10.5.0/3') }
			'Test/Fixed' { tzif('') }
			'Test/Bad' { [u8(1), 2, 3] }
			'Test/Rule' { tzif('<+0530>-5:30') }
			else { error('no ${name}') }
		}
	})
	for name in ['Test/Paris', 'Test/Fixed', 'Test/Rule', 'Test/Bad', 'UTC', 'GMT', 'Etc/UTC', 'Nope/Nowhere/Never', '',
		'../etc/passwd', '/abs'] {
		loc := time.load_location(name) or {
			println('load ${name}: ${err}')
			continue
		}
		mut zs := []string{}
		for ts in [i64(-2000000000), 0, 1700000000, 1720000000, 4000000000, 9000000000] {
			z := loc.zone_at(ts) or { time.Zone{} }
			zs << '${z.name}/${z.offset}/${z.is_dst}'
		}
		println('load ${name}: ${loc.name} ${zs}')
		lt := loc.unix_to_local(1720000000) or { time.Time{} }
		println('  ${show(lt)} ${lt.custom_format('YYYY-MM-DD HH:mm Z ZZ ZZZ')} ${lt.strftime('%Y-%m-%d %H:%M:%S %Z %z %s %%|%5Z|%-z|%^Z|%#Z|%010s|%Ez')}')
		ui := u.in(loc) or { time.Time{} }
		println('  ${show(ui)} ${show(lt.add(time.hour * 24 * 120))} ${show(lt.add_date(0, 4, 0))}')
		println('  ${lt.http_header_string()} ${lt.format_rfc3339()} ${lt == u} ${lt.unix() == u.unix()} ${lt.local_unix()}')
		ln := loc.unix_nanosecond_to_local(1720000000, 1_500_000_000) or { time.Time{} }
		println('  ${show(ln)} ${loc.offset_at(0) or { -1 }}')
		if l2 := lt.location() {
			println('  loc ${l2.name}')
		}
	}
	println(time.unix(0).location() == none)
	println(time.unix(0).zone() or { time.Zone{ name: 'err ${err}' } })
	println(t.strftime('%Y-%m-%d %H:%M:%S %j %a %b'))
	println(time.Time{ year: 2020, month: 1, day: 1 }.strftime('%Y %m'))
	mut jt := time.Time{}
	jt.from_json_number('1720000000') or { println(err) }
	println(jt.debug())
	for js in ['"2024-07-15T18:30:45.123Z"', '2024-07-15T18:30:45Z', '"1720000000"', '-5', 'abc', '""', '99999999999999999999'] {
		jt.from_json_string(js) or {
			println('json ${js}: ${err}')
			continue
		}
		println('json ${js}: ${jt.to_json()} ${jt.unix()}')
	}
	tm := C.tm{
		tm_year: 124
		tm_mon:  13
		tm_mday: 5
		tm_hour: 1
	}
	println(time.portable_timegm(&tm))
	tm2 := C.tm{
		tm_year: 124
		tm_mon:  -3
		tm_mday: 5
	}
	println(time.portable_timegm(&tm2))
	dd := time.Duration(2 * time.second)
	ts := dd.timespec()
	println(ts.tv_sec > time.unix_now())
	mut timer := time.new_timer(5 * time.millisecond)
	tt := <-timer.c
	println(tt.year > 2000)
	println(timer.stop())
	mut timer2 := time.new_timer(time.hour)
	println(timer2.stop())
	println(timer2.reset(time.millisecond))
	_ := <-timer2.c
	mut ticker := time.new_ticker(2 * time.millisecond)
	a := <-ticker.c
	b := <-ticker.c
	println(b >= a)
	ticker.stop()
	time.Time{ year: 2024, month: 2, day: 30 }.add_days(1)
}

// { dg-do run }
// { dg-output-file "time-api-3.out" }
