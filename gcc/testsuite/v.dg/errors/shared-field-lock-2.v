// Locking a shared field `x.f` of a shared struct X gives that field
// only: the struct's other fields still need X's own lock.

struct Alarms {
mut:
	times shared []int
	count int
}

fn main() {
	shared alarms := Alarms{}
	lock alarms.times {
		alarms.times << 1
		println(alarms.count) // { dg-error "needs an explicit" }
	}
	println(alarms.times) // { dg-error "needs an explicit" }
}
