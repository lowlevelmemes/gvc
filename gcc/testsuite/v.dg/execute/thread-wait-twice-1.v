// Several threads may wait for one.
// { dg-do run }

import time

fn work() int {
	time.sleep(5 * time.millisecond)
	return 7
}

fn wait_for(t thread int) int {
	return t.wait()
}

fn main() {
	for _ in 0 .. 20 {
		t := spawn work()
		mut others := []thread int{}
		for _ in 0 .. 4 {
			others << spawn wait_for(t)
		}
		for r in others.wait() {
			assert r == 7
		}
		assert t.wait() == 7
	}
}
