// The values of an enum may come from those of the enums of other modules, as
// integers.
// { dg-do run }
// { dg-output-file "enum-other-module-1.out" }
import os
import time as tm

type Mode = os.SeekMode

enum Where {
	start = int(os.SeekMode.start)
	end   = int(os.SeekMode.end) + 10
	after
	time  = int(tm.FormatTime.hhmm24) * 100
}

const size = int(os.SeekMode.end) + 2

fn main() {
	println('${int(Where.start)} ${int(Where.end)} ${int(Where.after)} ${int(Where.time)}')
	a := [size]int{}
	println(a.len)
}
