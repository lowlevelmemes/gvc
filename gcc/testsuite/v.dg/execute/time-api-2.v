// Time.custom_format and parse_duration, as the official time module has
// them.
module main

import time

fn main() {
	ts := [time.Time{
		year:   2024
		month:  1
		day:    1
		hour:   0
		minute: 5
		second: 9
	}, time.Time{
		year:   1999
		month:  12
		day:    31
		hour:   23
		minute: 59
		second: 59
	}, time.Time{
		year:  2023
		month: 7
		day:   22
		hour:  12
	}, time.Time{
		year:  5
		month: 3
		day:   3
		hour:  13
	}]
	fmts := ['YYYY-MM-DD HH:mm:ss', 'MMMM Mo YY N kk:mm:ss A', 'Do MMM dddd ddd dd d c', 'DDD DDDD DDDo w ww wo Q QQ Qo', 'h hh i ii k kk a A H M m s', 'NN [YYYY] x MMMMM YYYYY', '']
	for t in ts {
		for f in fmts {
			println(t.custom_format(f))
		}
	}
	for s in ['300ms', '-1.5h', '2h45m30.5s', '0', '+0', '-0', '1us', '1µs', '1μs', '1.000000001s', '.5s', '5.s', '.s', '1', '1x', 'ms', '', '-', '9223372036854775807ns', '9223372036854775808ns', '-9223372036854775808ns', '2562047h', '2562048h', '1h1h', '1.5', '3m.5s', '0.1234567891234567891h'] {
		d := time.parse_duration(s) or {
			println('${s}: ${err.msg()}')
			continue
		}
		println('${s}: ${i64(d)}')
	}
}

// { dg-do run }
// { dg-output-file "time-api-2.out" }
