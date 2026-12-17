// Functions and methods of the time module that the official one has, as it
// has them.
module main

import time

fn main() {
	ts := [time.unix(0), time.unix(1700000000), time.unix(-86400 * 400), time.Time{
		year:  2024
		month: 1
		day:   31
	}, time.Time{
		year:  2023
		month: 12
		day:   31
		hour:  23
	}, time.Time{
		year:  2020
		month: 2
		day:   29
	}, time.Time{
		year:  2021
		month: 1
		day:   3
	}]
	for t in ts {
		println('${t.weekday()} ${t.days_from_unix_epoch()} ${t.week_of_year()} ${t.add_date(0, 1, 0).format()} ${t.add_date(1, -13, 40).format()} ${t.add_date(0, 0, 0).format()} ${t.local_unix()} ${t.is_utc()} ${t.as_local().is_utc()} ${t.as_local().as_utc().is_utc()}')
	}
	println('${time.days_from_unix_epoch(2000, 3, 1)} ${time.date_from_days_after_unix_epoch(11017).format()} ${time.date_from_days_after_unix_epoch(-1).format()}')
	println('${time.unix_nanosecond(10, 1_500_000_000).format_ss_nano()} ${time.unix_nanosecond(10, -1).format_ss_nano()} ${time.unix_microsecond(0, -1).format_ss_micro()}')
	for d in [time.Duration(-5), 0, time.millisecond * 1500, time.Duration(i64(2147483648) * time.millisecond)] {
		print('${d.sys_milliseconds()} ')
	}
	println('')
	now := time.now()
	for d in [time.Duration(0), 10 * time.second, 5 * time.minute, 61 * time.minute, 3 * time.hour, 30 * time.hour, 5 * 24 * time.hour, 800 * 24 * time.hour, 400 * 24 * time.hour] {
		a := now.add(-d)
		b := now.add(d + 2 * time.second)
		println('${a.relative()} | ${b.relative()} | ${a.relative_short()} | ${b.relative_short()}')
	}
	println(time.unix_now() > 1700000000)
	println(time.clock() > 0)
}

// { dg-do run }
// { dg-output-file "time-api-1.out" }
