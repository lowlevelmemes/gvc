import math
import strings
import strconv
import time
import rand
import os
import sync

fn main() {
	// math
	println(math.sqrt(2.0))
	println(math.pi)
	println(math.sin(math.pi / 6))
	println(math.cos(0.0))
	println(math.floor(-2.5))
	println(math.ceil(2.1))
	println(math.round(2.5))
	println(math.round_to_even(2.5))
	println(math.trunc(-3.7))
	println(math.abs(-5))
	println(math.abs(-2.5))
	println(math.max(3, 7))
	println(math.min(1.5, 0.5))
	println(math.pow(2.0, 10.0))
	println(math.abs(math.exp(1.0) - math.e) < 1e-15)
	println(math.log(math.e))
	println(math.log10(1000.0))
	println(math.log2(8.0))
	println(math.atan2(1.0, 1.0) * 4)
	println(math.hypot(3.0, 4.0))
	println(math.cbrt(27.0))
	println(math.fmod(7.5, 2.0))
	println(math.gcd(48, 18))
	println(math.lcm(4, 6))
	println(math.is_nan(math.nan()))
	println(math.inf(1))
	println(math.tan(math.pi / 4))
	println(math.sin(1.0e10))
	println(math.asin(1.0) * 2)
	println(math.tanh(0.5))
	println(max_i32)
	println(math.radians(180.0))
	div := math.divide_floored(-10, 7)
	println('${div.quot} ${div.rem}')
	println(math.modulo_floored(-10, 7))
	// strings
	mut sb := strings.new_builder(16)
	sb.write_string('hello')
	sb.write_u8(` `)
	sb.write_rune(`w`)
	sb.writeln('orld')
	sb.write_string('x=${42}')
	println(sb.len)
	s := sb.str()
	println(s)
	println(sb.len)
	println(strings.repeat(`-`, 5))
	println(strings.levenshtein_distance('kitten', 'sitting'))
	// strconv
	println(strconv.atoi('123')!)
	println(strconv.atoi('-1_000')!)
	strconv.atoi('12a') or { println('error: ${err}') }
	println(strconv.parse_int('ff', 16, 64)!)
	println(strconv.parse_int('0x1F', 0, 64)!)
	println(strconv.parse_uint('777', 8, 64)!)
	println(strconv.atof64('3.25')!)
	println(strconv.format_int(-255, 16))
	println(strconv.format_uint(35, 36))
	println(strconv.f64_to_str(999984.0, 1))
	// time
	d := time.Duration(1500 * time.millisecond)
	println(d)
	println(d.seconds())
	println(time.Duration(90 * time.second))
	println(time.Duration(2 * time.hour + 3 * time.minute + 4 * time.second))
	println(time.Duration(1234))
	t := time.unix(1700000000)
	println(t)
	println(t.format())
	println(t.weekday_str())
	println(t.unix())
	t2 := time.new(time.Time{
		year: 2024
		month: 2
		day: 29
		hour: 12
	})
	println(t2.unix())
	println(t2.day_of_week())
	println(t2.add_days(1).ymmdd())
	println((t2 - t).hours() > 0)
	println(time.is_leap_year(2000))
	println(time.days_in_month(2, 2023)!)
	p := time.parse('2020-12-25 10:30:00')!
	println(p.unix())
	println(p.http_header_string())
	p2 := time.parse_rfc3339('2020-12-25T10:30:00.5+01:00')!
	println(p2.format_ss_milli())
	sw := time.new_stopwatch()
	time.sleep(20 * time.millisecond)
	el := sw.elapsed().milliseconds()
	println(el >= 20 && el < 1000)
	now := time.now()
	println(now.year >= 2024)
	// rand
	rand.seed([u32(1), 2])
	a := rand.u64()
	rand.seed([u32(1), 2])
	b := rand.u64()
	println(a == b)
	n := rand.intn(10)!
	println(n >= 0 && n < 10)
	f := rand.f64()
	println(f >= 0 && f < 1)
	println(rand.string(8).len)
	rand.intn(0) or { println('rand error: ${err}') }
	mut arr := [1, 2, 3, 4, 5, 6, 7, 8]
	rand.shuffle(mut arr)!
	arr.sort()
	println(arr)
	println(rand.uuid_v4().len)
	// os
	println(os.args.len >= 1)
	println(os.file_name('/a/b/c.txt'))
	println(os.dir('/a/b/c.txt'))
	println(os.file_ext('x.tar.gz'))
	println(os.join_path('a', 'b', 'c'))
	println(os.norm_path('/a/./b/../c//d'))
	tmp := os.join_path(os.temp_dir(), 'gvc_stdlib_test_${os.getpid()}')
	os.mkdir_all(os.join_path(tmp, 'sub'))!
	fpath := os.join_path(tmp, 'sub', 'f.txt')
	os.write_file(fpath, 'line1\nline2\n')!
	println(os.read_file(fpath)!)
	println(os.read_lines(fpath)!)
	println(os.exists(fpath))
	println(os.is_dir(tmp))
	println(os.is_file(fpath))
	println(os.file_size(fpath))
	mut af := os.open_append(fpath)!
	af.write_string('line3\n')!
	af.close()
	println(os.read_lines(fpath)!.len)
	println(os.ls(os.join_path(tmp, 'sub'))!)
	os.rmdir_all(tmp)!
	println(os.exists(tmp))
	os.read_file('/nonexistent/file') or { println('read error ok') }
	res := os.execute('echo hi')
	println('${res.exit_code} ${res.output.trim_space()}')
	println(os.getenv('GVC_TEST_UNSET_VAR') == '')
	os.setenv('GVC_TEST_VAR', 'xyz', true)
	println(os.getenv('GVC_TEST_VAR'))
	// sync
	mut wg := sync.new_waitgroup()
	mut mtx := sync.new_mutex()
	mut counter := &[0]
	wg.add(4)
	for _ in 0 .. 4 {
		spawn fn [mut wg, mut mtx, counter] () {
			for _ in 0 .. 1000 {
				mtx.lock()
				unsafe {
					counter[0]++
				}
				mtx.unlock()
			}
			wg.done()
		}()
	}
	wg.wait()
	println(unsafe { counter[0] })
	mut once := sync.new_once()
	for _ in 0 .. 3 {
		once.do(fn () {
			println('once')
		})
	}
}

// { dg-do run }
// { dg-output-file "stdlib.out" }
