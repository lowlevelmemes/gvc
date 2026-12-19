// `lock x.f` of a shared field F of a shared struct X locks F, which is
// then reached through X without X's lock, also in a method of a shared
// receiver, as with the official compiler.

struct Alarms {
mut:
	times shared []int
}

fn (shared alarms Alarms) add(alarm int) {
	lock alarms.times {
		if alarms.times.any(it == alarm) {
			return
		}
		println(alarms.times.filter(it > 1))
		alarms.times << alarm
	}
}

fn main() {
	shared alarms := Alarms{
		times: []int{cap: 10}
	}
	alarms.add(1)
	alarms.add(2)
	alarms.add(2)
	lock alarms.times {
		println(alarms.times)
		println(alarms.times.len)
	}
	rlock alarms.times {
		println(alarms.times.map(it * 10))
	}
}

// { dg-output-file "shared-field-lock-1.out" }
