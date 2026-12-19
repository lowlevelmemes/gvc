// A program can handle, ignore and get every signal that os.Signal names,
// while the collector, which stops threads with signals, runs.
import os
import sync
import time

__global hits [65]int

fn count(s os.Signal) {
	hits[int(s)]++
}

fn work(ch chan int, block bool, mut wg sync.WaitGroup) {
	if block {
		os.signal_ignore(.usr1, .usr2, .xcpu, .xfsz)
		$if linux {
			os.signal_ignore(.pwr)
		}
	}
	mut total := 0
	for {
		n := <-ch or { break }
		total += '${n}'.repeat(3).len
	}
	println(total > 0)
	wg.done()
}

fn main() {
	mut signals := {
		'USR1': os.Signal.usr1
		'USR2': os.Signal.usr2
		'XCPU': os.Signal.xcpu
		'XFSZ': os.Signal.xfsz
	}
	$if linux {
		signals['PWR'] = os.Signal.pwr
	}
	for _, s in signals {
		os.signal_opt(s, count)!
	}
	ch := chan int{}
	mut wg := sync.new_waitgroup()
	for i in 0 .. 4 {
		wg.add(1)
		spawn work(ch, i == 3, mut wg)
	}
	for i in 0 .. 40 {
		ch <- 1000 + i
		gc_collect()
	}
	for name, s in signals {
		if hits[int(s)] != 0 {
			println('${name} came ${hits[int(s)]} times by itself')
		}
		for i in 0 .. 5 {
			os.execute('kill -${name} ${os.getpid()}')
			for _ in 0 .. 5000 {
				if hits[int(s)] > i {
					break
				}
				time.sleep(time.millisecond)
			}
			ch <- i
			gc_collect()
		}
		if name != 'PWR' || hits[int(s)] != 5 {
			println('${name} ${hits[int(s)]}')
		}
	}
	ch.close()
	wg.wait()
}

// { dg-output-file "gc-user-signals-1.out" }
