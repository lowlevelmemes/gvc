// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module time

// Time zones, as the official time module has them: locations of the
// IANA time zone database, read from TZif files, with the POSIX TZ rules
// at their ends, and fixed offsets.

fn C.__v_os_getenv(key string, found &bool) string
fn C.__v_os_access(path string, mode int) int
fn C.__v_os_readlink(path string, err &int) string
fn C.__v_read_file_bytes(path string, ok &bool) []u8
fn C.__v_mutex_new() voidptr
fn C.__v_mutex_lock(m voidptr)
fn C.__v_mutex_unlock(m voidptr)

// ZoneinfoLoaderFn returns the TZif data of the time zone location `name`.
pub type ZoneinfoLoaderFn = fn (name string) ![]u8

// Zone is a rule of a location: its abbreviation, offset east of UTC in
// seconds, and whether it is daylight saving time.
pub struct Zone {
pub:
	name   string
	offset int
	is_dst bool
}

// Location is a time zone location, such as Europe/Paris.
@[heap]
pub struct Location {
pub:
	name string
mut:
	zones       []Zone
	transitions []ZoneTransition
	posix       PosixZoneRule
	has_posix   bool
}

struct ZoneTransition {
	when  i64
	index int
}

struct PosixZoneRule {
	std_name   string
	std_offset int
	dst_name   string
	dst_offset int
	start      PosixRule
	end        PosixRule
	has_dst    bool
}

enum PosixRuleKind {
	month_week_day
	julian_no_leap
	day_of_year
}

enum PosixTimeBasis {
	wall
	standard
	utc
}

struct PosixRule {
	kind    PosixRuleKind
	month   int
	week    int
	weekday int
	day     int
	seconds int
	basis   PosixTimeBasis
}

// The directories of the time zone database on Unix systems.
const zoneinfo_dirs = ['/usr/share/zoneinfo', '/usr/share/lib/zoneinfo', '/usr/lib/locale/TZ',
	'/etc/zoneinfo']!

const max_posix_transition_seconds = 167 * seconds_per_hour + 59 * seconds_per_minute + 59

struct ZoneinfoRegistry {
mut:
	mutex   voidptr
	loaders []ZoneinfoLoaderFn
}

const zoneinfo_registry = &ZoneinfoRegistry{
	mutex: C.__v_mutex_new()
}

// register_zoneinfo_loader registers `loader` to give the TZif data of the
// locations that the time zone database does not have.
pub fn register_zoneinfo_loader(loader ZoneinfoLoaderFn) {
	unsafe {
		mut r := zoneinfo_registry
		C.__v_mutex_lock(r.mutex)
		r.loaders << loader
		C.__v_mutex_unlock(r.mutex)
	}
}

fn zoneinfo_loaders() []ZoneinfoLoaderFn {
	r := zoneinfo_registry
	C.__v_mutex_lock(r.mutex)
	loaders := r.loaders.clone()
	C.__v_mutex_unlock(r.mutex)
	return loaders
}

// load_location returns the location `name` of the IANA time zone
// database, such as Europe/Paris, read from the directory or zip file of
// the ZONEINFO environment variable, from the system's database, or from
// the registered loaders; Local is the local time zone.
pub fn load_location(name string) !&Location {
	if name == '' || name.contains('..') || name.starts_with('/') || name.starts_with('\\') {
		return error('invalid time zone location "${name}"')
	}
	if name == 'Local' {
		return local_location()
	}
	if name in ['UTC', 'Etc/UTC', 'Etc/GMT', 'GMT'] {
		return &Location{
			name:  name
			zones: [Zone{
				name:   if name == 'GMT' || name == 'Etc/GMT' { 'GMT' } else { 'UTC' }
				offset: 0
			}]
		}
	}
	mut sources := []string{}
	mut found := false
	zoneinfo := C.__v_os_getenv('ZONEINFO', &found)
	if found && zoneinfo != '' {
		sources << zoneinfo
	}
	for dir in zoneinfo_dirs {
		sources << dir
	}
	mut first_error := ?IError(none)
	for source in sources {
		if data := zoneinfo_from_source(source, name) {
			return parse_tzif_location(name, data) or {
				if first_error == none {
					first_error = err
				}
				continue
			}
		}
	}
	for loader in zoneinfo_loaders() {
		if data := loader(name) {
			return parse_tzif_location(name, data) or {
				if first_error == none {
					first_error = err
				}
				continue
			}
		}
	}
	if err := first_error {
		return err
	}
	return error('unknown time zone location "${name}"')
}

fn zoneinfo_exists(path string) bool {
	return C.__v_os_access(path, 0) == 0
}

fn zoneinfo_is_dir(path string) bool {
	return C.__v_os_access(path + '/.', 0) == 0
}

fn zoneinfo_read_file(path string) ![]u8 {
	if zoneinfo_is_dir(path) {
		return error('"${path}" is a directory')
	}
	mut ok := false
	data := C.__v_read_file_bytes(path, &ok)
	if !ok {
		return error('failed to open "${path}"')
	}
	return data
}

fn zoneinfo_from_source(source string, name string) ![]u8 {
	if zoneinfo_is_dir(source) {
		return zoneinfo_read_file(source.trim_right('/') + '/' + name)
	}
	if zoneinfo_exists(source) {
		return zoneinfo_zip_entry(zoneinfo_read_file(source)!, name)
	}
	return error('time zone source "${source}" does not exist')
}

fn le_u16(data []u8, at int) int {
	if at < 0 || at > data.len - 2 {
		return 0
	}
	return int(data[at]) | int(data[at + 1]) << 8
}

fn le_u32(data []u8, at int) u32 {
	if at < 0 || at > data.len - 4 {
		return 0
	}
	return u32(data[at]) | u32(data[at + 1]) << 8 | u32(data[at + 2]) << 16 | u32(data[at + 3]) << 24
}

// zoneinfo_zip_entry returns the stored, uncompressed entry `name` of the
// zip file `data`, as the zoneinfo.zip of Go and V have them.
fn zoneinfo_zip_entry(data []u8, name string) ![]u8 {
	if data.len < 22 {
		return error('invalid zoneinfo.zip')
	}
	lowest := if data.len > 65535 + 22 { data.len - 65535 - 22 } else { 0 }
	mut eocd := -1
	for at := data.len - 22; at >= lowest; at-- {
		if le_u32(data, at) == 0x0605_4b50 && le_u16(data, at + 20) == data.len - at - 22 {
			eocd = at
			break
		}
	}
	if eocd < 0 {
		return error('invalid zoneinfo.zip')
	}
	if le_u16(data, eocd + 4) != 0 || le_u16(data, eocd + 6) != 0
		|| le_u16(data, eocd + 8) != le_u16(data, eocd + 10) {
		return error('unsupported multi-disk zoneinfo.zip')
	}
	entries := le_u16(data, eocd + 10)
	dir_size := u64(le_u32(data, eocd + 12))
	dir_at := u64(le_u32(data, eocd + 16))
	if dir_at > u64(eocd) || dir_size > u64(eocd) - dir_at {
		return error('invalid zoneinfo.zip')
	}
	mut at := int(dir_at)
	for _ in 0 .. entries {
		if at < 0 || at > data.len - 46 || le_u32(data, at) != 0x0201_4b50 {
			return error('invalid zoneinfo.zip')
		}
		flags := le_u16(data, at + 8)
		method := le_u16(data, at + 10)
		packed := u64(le_u32(data, at + 20))
		size := u64(le_u32(data, at + 24))
		name_len := le_u16(data, at + 28)
		record := 46 + name_len + le_u16(data, at + 30) + le_u16(data, at + 32)
		header := u64(le_u32(data, at + 42))
		if record > data.len - at {
			return error('invalid zoneinfo.zip')
		}
		entry := data[at + 46..at + 46 + name_len].bytestr()
		at += record
		if entry != name {
			continue
		}
		if flags & 1 != 0 {
			return error('unsupported encrypted time zone entry "${name}"')
		}
		if method != 0 || packed != size {
			return error('unsupported compressed time zone entry "${name}"')
		}
		if header > u64(data.len) || size > u64(data.len) {
			return error('invalid time zone entry "${name}"')
		}
		h := int(header)
		n := int(size)
		if h > data.len - 30 || le_u32(data, h) != 0x0403_4b50 || le_u16(data, h + 8) != 0 {
			return error('invalid time zone entry "${name}"')
		}
		local_name_len := le_u16(data, h + 26)
		start := h + 30 + local_name_len + le_u16(data, h + 28)
		if start - h > data.len - h {
			return error('invalid time zone entry "${name}"')
		}
		if data[h + 30..h + 30 + local_name_len].bytestr() != name {
			return error('invalid time zone entry "${name}"')
		}
		if n > data.len - start {
			return error('truncated time zone entry "${name}"')
		}
		return data[start..start + n].clone()
	}
	return error('unknown time zone location "${name}"')
}

fn be_i32(data []u8, at int) int {
	return int(i32(u32(data[at]) << 24 | u32(data[at + 1]) << 16 | u32(data[at + 2]) << 8 | u32(data[at +
		3])))
}

fn be_i64(data []u8, at int) i64 {
	mut v := u64(0)
	for i in 0 .. 8 {
		v = v << 8 | u64(data[at + i])
	}
	return i64(v)
}

struct TzifCounts {
	version   u8
	isut      int
	isstd     int
	leap      int
	time      int
	typ       int
	character int
}

fn tzif_counts(data []u8, at int) !TzifCounts {
	if at < 0 || at > data.len - 44 || data[at..at + 4].bytestr() != 'TZif' {
		return error('invalid TZif data')
	}
	c := TzifCounts{
		version:   data[at + 4]
		isut:      be_i32(data, at + 20)
		isstd:     be_i32(data, at + 24)
		leap:      be_i32(data, at + 28)
		time:      be_i32(data, at + 32)
		typ:       be_i32(data, at + 36)
		character: be_i32(data, at + 40)
	}
	if c.isut < 0 || c.isstd < 0 || c.leap < 0 || c.time < 0 || c.typ < 0 || c.character < 0 {
		return error('invalid TZif header counts')
	}
	return c
}

fn tzif_body_size(c TzifCounts, time_size int) !int {
	size := i64(c.time) * i64(time_size + 1) + i64(c.typ) * 6 + i64(c.character) +
		i64(c.leap) * i64(time_size + 4) + i64(c.isstd) + i64(c.isut)
	if size > i64(max_int) {
		return error('TZif data is too large')
	}
	return int(size)
}

// parse_tzif_location reads the TZif `data` of the location `name`: of a
// file of version 2 or later, the part with 64-bit times.
fn parse_tzif_location(name string, data []u8) !&Location {
	c := tzif_counts(data, 0)!
	if c.version >= `2` && c.version <= `4` {
		size := tzif_body_size(c, 4)!
		if 44 > data.len || size > data.len - 44 {
			return error('truncated TZif data for "${name}"')
		}
		c2 := tzif_counts(data, 44 + size)!
		return tzif_location(name, data, 88 + size, c2, 8)
	}
	return tzif_location(name, data, 44, c, 4)
}

fn tzif_location(name string, data []u8, start int, c TzifCounts, time_size int) !&Location {
	if c.typ <= 0 {
		return error('time zone location "${name}" has no zone rules')
	}
	size := tzif_body_size(c, time_size)!
	if start < 0 || start > data.len || size > data.len - start {
		return error('truncated TZif data for "${name}"')
	}
	mut at := start
	mut times := []i64{len: c.time}
	for i in 0 .. c.time {
		times[i] = if time_size == 8 { be_i64(data, at) } else { i64(be_i32(data, at)) }
		at += time_size
	}
	indices := data[at..at + c.time].clone()
	at += c.time
	types_at := at
	at += c.typ * 6
	abbrevs := data[at..at + c.character]
	at += c.character
	mut zones := []Zone{cap: c.typ}
	for i in 0 .. c.typ {
		p := types_at + i * 6
		zones << Zone{
			name:   tzif_abbrev(abbrevs, int(data[p + 5]))
			offset: be_i32(data, p)
			is_dst: data[p + 4] != 0
		}
	}
	mut transitions := []ZoneTransition{cap: c.time}
	for i in 0 .. c.time {
		if int(indices[i]) >= zones.len {
			return error('invalid TZif transition in "${name}"')
		}
		transitions << ZoneTransition{
			when:  times[i]
			index: int(indices[i])
		}
	}
	at += c.leap * (time_size + 4) + c.isstd + c.isut
	// The POSIX TZ rule of the times after the last transition, between
	// two new lines.
	mut posix := PosixZoneRule{}
	mut has_posix := false
	if at < data.len && data[at] == `\n` {
		mut end := at + 1
		for end < data.len && data[end] != `\n` {
			end++
		}
		if end > at + 1 {
			if rule := parse_posix_zone_rule(data[at + 1..end].bytestr()) {
				posix = rule
				has_posix = true
			}
		}
	}
	return &Location{
		name:        name
		zones:       zones
		transitions: transitions
		posix:       posix
		has_posix:   has_posix
	}
}

fn tzif_abbrev(data []u8, start int) string {
	if start < 0 || start >= data.len {
		return ''
	}
	mut end := start
	for end < data.len && data[end] != 0 {
		end++
	}
	return data[start..end].bytestr()
}

// parse_posix_zone_rule reads a POSIX TZ rule, such as
// CET-1CEST,M3.5.0,M10.5.0/3.
fn parse_posix_zone_rule(text string) !PosixZoneRule {
	std_name, mut at := posix_name(text, 0)!
	std_offset, after_std := posix_offset(text, at)!
	at = after_std
	if at == text.len {
		return PosixZoneRule{
			std_name:   std_name
			std_offset: std_offset
		}
	}
	dst_name, after_name := posix_name(text, at)!
	at = after_name
	mut dst_offset := std_offset + seconds_per_hour
	if at < text.len && text[at] != `,` {
		off, after_off := posix_offset(text, at)!
		dst_offset = off
		at = after_off
	}
	if at == text.len {
		// The rules of the United States.
		return PosixZoneRule{
			std_name:   std_name
			std_offset: std_offset
			dst_name:   dst_name
			dst_offset: dst_offset
			start:      PosixRule{
				kind:    .month_week_day
				month:   3
				week:    2
				seconds: 2 * seconds_per_hour
			}
			end:        PosixRule{
				kind:    .month_week_day
				month:   11
				week:    1
				seconds: 2 * seconds_per_hour
			}
			has_dst:    true
		}
	}
	if text[at] != `,` {
		return error('unsupported POSIX time zone rule "${text}"')
	}
	parts := text[at + 1..].split(',')
	if parts.len != 2 {
		return error('unsupported POSIX time zone rule "${text}"')
	}
	return PosixZoneRule{
		std_name:   std_name
		std_offset: std_offset
		dst_name:   dst_name
		dst_offset: dst_offset
		start:      posix_date_rule(parts[0])!
		end:        posix_date_rule(parts[1])!
		has_dst:    true
	}
}

fn posix_name(text string, start int) !(string, int) {
	if start >= text.len {
		return error('missing POSIX time zone name')
	}
	if text[start] == `<` {
		end := text.index_after('>', start + 1) or { -1 }
		if end < 0 {
			return error('unterminated POSIX time zone name')
		}
		return text[start + 1..end], end + 1
	}
	mut at := start
	for at < text.len && ((text[at] >= `A` && text[at] <= `Z`) || (text[at] >= `a` && text[at] <= `z`)) {
		at++
	}
	if at == start {
		return error('missing POSIX time zone name')
	}
	return text[start..at], at
}

fn posix_number(text string, start int) !(int, int) {
	mut at := start
	for at < text.len && text[at] >= `0` && text[at] <= `9` {
		at++
	}
	if at == start {
		return error('missing POSIX number')
	}
	return text[start..at].int(), at
}

fn posix_number_text(text string) !int {
	n, end := posix_number(text, 0)!
	if end != text.len {
		return error('missing POSIX number')
	}
	return n
}

// posix_hms reads h[:m[:s]] at `start`.
fn posix_hms(text string, start int) !(int, int, int, int) {
	h, mut at := posix_number(text, start)!
	mut m := 0
	mut s := 0
	if at < text.len && text[at] == `:` {
		m, at = posix_number(text, at + 1)!
	}
	if at < text.len && text[at] == `:` {
		s, at = posix_number(text, at + 1)!
	}
	return h, m, s, at
}

// posix_offset reads an offset west of UTC, which it returns east of it.
fn posix_offset(text string, start int) !(int, int) {
	mut at := start
	mut sign := -1
	if at < text.len && (text[at] == `-` || text[at] == `+`) {
		if text[at] == `-` {
			sign = 1
		}
		at++
	}
	h, m, s, end := posix_hms(text, at)!
	if h > 168 || m > 59 || s > 59 {
		return error('unsupported POSIX time zone offset "${text[start..end]}"')
	}
	return sign * (h * seconds_per_hour + m * seconds_per_minute + s), end
}

fn posix_time(text string) !(int, PosixTimeBasis) {
	if text == '' {
		return error('unsupported POSIX time "${text}"')
	}
	mut at := 0
	mut sign := 1
	if text[0] == `-` || text[0] == `+` {
		if text[0] == `-` {
			sign = -1
		}
		at++
	}
	h, m, s, end := posix_hms(text, at)!
	at = end
	mut basis := PosixTimeBasis.wall
	if at < text.len {
		basis = match text[at] {
			`w` { PosixTimeBasis.wall }
			`s` { PosixTimeBasis.standard }
			`u`, `g`, `z` { PosixTimeBasis.utc }
			else { return error('unsupported POSIX time "${text}"') }
		}
		at++
	}
	secs := h * seconds_per_hour + m * seconds_per_minute + s
	if at != text.len || m > 59 || s > 59 || secs > max_posix_transition_seconds {
		return error('unsupported POSIX time "${text}"')
	}
	return sign * secs, basis
}

// posix_date_rule reads Mm.w.d, Jn or n, with an optional /time.
fn posix_date_rule(text string) !PosixRule {
	parts := text.split('/')
	if parts.len > 2 {
		return error('unsupported POSIX time zone date rule "${text}"')
	}
	date := parts[0]
	mut secs := 2 * seconds_per_hour
	mut basis := PosixTimeBasis.wall
	if parts.len > 1 {
		secs, basis = posix_time(parts[1])!
	}
	if date.starts_with('M') {
		f := date[1..].split('.')
		if f.len != 3 {
			return error('unsupported POSIX time zone date rule "${text}"')
		}
		month := posix_number_text(f[0])!
		week := posix_number_text(f[1])!
		weekday := posix_number_text(f[2])!
		if month < 1 || month > 12 || week < 1 || week > 5 || weekday < 0 || weekday > 6 {
			return error('unsupported POSIX time zone date rule "${text}"')
		}
		return PosixRule{
			kind:    .month_week_day
			month:   month
			week:    week
			weekday: weekday
			seconds: secs
			basis:   basis
		}
	}
	if date.starts_with('J') {
		day := posix_number_text(date[1..])!
		if day < 1 || day > 365 {
			return error('unsupported POSIX time zone date rule "${text}"')
		}
		return PosixRule{
			kind:    .julian_no_leap
			day:     day
			seconds: secs
			basis:   basis
		}
	}
	day := posix_number_text(date)!
	if day < 0 || day > 365 {
		return error('unsupported POSIX time zone date rule "${text}"')
	}
	return PosixRule{
		kind:    .day_of_year
		day:     day
		seconds: secs
		basis:   basis
	}
}

// date_of_year_day returns the date of the day `ordinal`, from 1, of
// `year`.
fn date_of_year_day(year int, ordinal int) (int, int, int) {
	mut day := ordinal
	for month in 1 .. 13 {
		n := days_in_month(month, year) or { 31 }
		if day <= n {
			return year, month, day
		}
		day -= n
	}
	return year + 1, 1, day
}

fn (rule PosixRule) date(year int) (int, int, int) {
	match rule.kind {
		.month_week_day {
			// The day `weekday`, from 0 for Sunday, of the week `week`,
			// where 5 is the last one.
			first := day_of_week(year, rule.month, 1) % 7
			mut day := 1 + (rule.weekday - first + 7) % 7 + (rule.week - 1) * 7
			n := days_in_month(rule.month, year) or { 31 }
			if rule.week == 5 {
				for day + 7 <= n {
					day += 7
				}
				if day > n {
					day -= 7
				}
			}
			return year, rule.month, day
		}
		.julian_no_leap {
			mut ordinal := rule.day
			if is_leap_year(year) && ordinal >= 60 {
				ordinal++
			}
			return date_of_year_day(year, ordinal)
		}
		.day_of_year {
			return date_of_year_day(year, rule.day + 1)
		}
	}
}

// transition returns when `date_rule` applies in `year`, in UTC, where
// `before` is the offset in force before it.
fn (rule PosixZoneRule) transition(year int, date_rule PosixRule, before int) i64 {
	y, m, d := date_rule.date(year)
	wall := days_from_civil(y, m, d) * seconds_per_day
	basis := match date_rule.basis {
		.wall { before }
		.standard { rule.std_offset }
		.utc { 0 }
	}
	return wall + i64(date_rule.seconds) - i64(basis)
}

fn (rule PosixZoneRule) zone_at(unix_time i64) Zone {
	if !rule.has_dst {
		return Zone{
			name:   rule.std_name
			offset: rule.std_offset
		}
	}
	// The latest transition until `unix_time`, around its year, as a rule
	// at the new year of the local time can fall in another year of UTC.
	year := unix(unix_time + i64(rule.std_offset)).year
	mut found := false
	mut latest := i64(0)
	mut dst := false
	for y in year - 2 .. year + 2 {
		start := rule.transition(y, rule.start, rule.std_offset)
		if start <= unix_time && (!found || start >= latest) {
			found = true
			latest = start
			dst = true
		}
		end := rule.transition(y, rule.end, rule.dst_offset)
		if end <= unix_time && (!found || end >= latest) {
			found = true
			latest = end
			dst = false
		}
	}
	if dst {
		return Zone{
			name:   rule.dst_name
			offset: rule.dst_offset
			is_dst: true
		}
	}
	return Zone{
		name:   rule.std_name
		offset: rule.std_offset
	}
}

fn location_of_posix_rule(name string, rule PosixZoneRule) &Location {
	mut zones := [Zone{
		name:   rule.std_name
		offset: rule.std_offset
	}]
	if rule.has_dst {
		zones << Zone{
			name:   rule.dst_name
			offset: rule.dst_offset
			is_dst: true
		}
	}
	return &Location{
		name:      name
		zones:     zones
		posix:     rule
		has_posix: true
	}
}

// local_location returns the local time zone: that of the TZ environment
// variable, a name, a file or a POSIX rule, or of /etc/localtime, or else
// a single zone with the offset of local time now.
fn local_location() !&Location {
	mut found := false
	tz := C.__v_os_getenv('TZ', &found)
	if found {
		if tz == '' {
			return load_location('UTC')
		}
		if tz.starts_with(':') || tz.starts_with('/') {
			path := if tz.starts_with(':') { tz[1..] } else { tz }
			if path != '' {
				if data := zoneinfo_read_file(path) {
					return parse_tzif_location('Local', data) or { fixed_local_location() }
				}
				if !path.starts_with('/') {
					return load_location(path) or {
						if rule := parse_posix_zone_rule(path) {
							return location_of_posix_rule('Local', rule)
						}
						fixed_local_location()
					}
				}
			}
		} else if tz != 'Local' {
			return load_location(tz) or {
				if rule := parse_posix_zone_rule(tz) {
					return location_of_posix_rule('Local', rule)
				}
				fixed_local_location()
			}
		}
	}
	mut err := 0
	target := C.__v_os_readlink('/etc/localtime', &err)
	if err == 0 && target != '' {
		marker := target.index('/zoneinfo/') or { -1 }
		if marker >= 0 {
			return load_location(target[marker + 10..]) or { fixed_local_location() }
		}
	}
	if zoneinfo_exists('/etc/localtime') {
		if data := zoneinfo_read_file('/etc/localtime') {
			return parse_tzif_location('Local', data) or { fixed_local_location() }
		}
	}
	return fixed_local_location()
}

fn fixed_local_location() &Location {
	return &Location{
		name:  'Local'
		zones: [Zone{
			name:   'Local'
			offset: offset()
		}]
	}
}

fn (loc &Location) first_standard_zone() int {
	for i, z in loc.zones {
		if !z.is_dst {
			return i
		}
	}
	return 0
}

// zone_at returns the zone of the location at the Unix time `unix_time`.
pub fn (loc &Location) zone_at(unix_time i64) !Zone {
	if loc.zones.len == 0 {
		return error('time zone location "${loc.name}" has no zone rules')
	}
	if loc.has_posix && (loc.transitions.len == 0
		|| unix_time >= loc.transitions[loc.transitions.len - 1].when) {
		return loc.posix.zone_at(unix_time)
	}
	if loc.transitions.len == 0 {
		return loc.zones[0]
	}
	if unix_time < loc.transitions[0].when {
		return loc.zones[loc.first_standard_zone()]
	}
	// The last transition until `unix_time`.
	mut lo := 0
	mut hi := loc.transitions.len
	for lo < hi {
		mid := lo + (hi - lo) / 2
		if loc.transitions[mid].when <= unix_time {
			lo = mid + 1
		} else {
			hi = mid
		}
	}
	i := loc.transitions[lo - 1].index
	if i < 0 || i >= loc.zones.len {
		return error('time zone location "${loc.name}" has an invalid transition')
	}
	return loc.zones[i]
}

// offset_at returns the offset east of UTC, in seconds, of the location at
// the Unix time `unix_time`.
pub fn (loc &Location) offset_at(unix_time i64) !int {
	return (loc.zone_at(unix_time)!).offset
}

// unix_to_local returns the Unix time `unix_time` in the location.
pub fn (loc &Location) unix_to_local(unix_time i64) !Time {
	return loc.unix_nanosecond_to_local(unix_time, 0)
}

// unix_nanosecond_to_local returns the Unix time `unix_time` and
// `nanosecond` in the location: its calendar fields are the wall clock
// time there, its unix() the instant.
pub fn (loc &Location) unix_nanosecond_to_local(unix_time i64, nanosecond int) !Time {
	if nanosecond < 0 || nanosecond >= 1_000_000_000 {
		u := unix_nanosecond(unix_time, nanosecond)
		return loc.unix_nanosecond_to_local(u.unix, u.nanosecond)
	}
	zone := loc.zone_at(unix_time)!
	wall := unix_nanosecond(unix_time + i64(zone.offset), nanosecond)
	return Time{
		loc:        loc
		unix:       unix_time
		year:       wall.year
		month:      wall.month
		day:        wall.day
		hour:       wall.hour
		minute:     wall.minute
		second:     wall.second
		nanosecond: nanosecond
	}
}

// in returns `t` in the location `loc`.
pub fn (t Time) in(loc &Location) !Time {
	return loc.unix_nanosecond_to_local(t.unix(), t.nanosecond)
}

// location returns the location of `t`, if it has one.
pub fn (t Time) location() ?&Location {
	if !t.has_location() {
		return none
	}
	return t.loc
}

// zone returns the zone of `t` in its location.
pub fn (t Time) zone() !Zone {
	if loc := t.location() {
		return loc.zone_at(t.unix())
	}
	return error('time has no IANA location')
}

fn (t Time) has_location() bool {
	return t.loc != unsafe { nil }
}

// fixed_offset_time returns `wall`, whose calendar fields are the wall
// clock at `offset` seconds east of UTC, in a location of that offset.
fn fixed_offset_time(wall Time, offset int) Time {
	return Time{
		...wall
		loc:  &Location{
			zones: [Zone{
				offset: offset
			}]
		}
		unix: wall.unix - i64(offset)
	}
}
