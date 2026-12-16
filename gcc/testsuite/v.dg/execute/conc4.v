import sync
import time

fn maybe_square(i int) !int {
	if i < 0 {
		return error('negative input')
	}
	return i * i
}

struct Counter {
mut:
	value int
}

fn (shared counter Counter) increment() {
	lock counter {
		counter.value += 1
	}
}

fn count(shared words map[string]int, text string, mut wg sync.WaitGroup) {
	for word in text.split(' ') {
		lock words {
			words[word]++
		}
	}
	wg.done()
}

fn main() {
	mut threads := []thread !int{}
	for i in 1 .. 4 {
		threads << spawn maybe_square(i)
	}
	values := threads.wait() or { panic(err) }
	println(values)
	shared counter := Counter{}
	t1 := spawn counter.increment()
	t2 := spawn counter.increment()
	t1.wait()
	t2.wait()
	rlock counter {
		println('Final value: ${counter.value}')
	}
	shared words := map[string]int{}
	mut wg := sync.new_waitgroup()
	wg.add(2)
	spawn count(shared words, 'a b a', mut wg)
	spawn count(shared words, 'b c', mut wg)
	wg.wait()
	rlock words {
		println(words['a'])
		println('c' in words)
		println(words.len)
	}
	ch := chan int{cap: 2}
	println(ch.try_push(42))
	println(ch.len)
	println(ch.cap)
	println(ch.closed)
	mut got := 0
	println(ch.try_pop(mut got))
	println(got)
	println(ch.try_pop(mut got))
	ich := chan int{cap: 5}
	for i in 0 .. 5 {
		ich <- i
	}
	for _ in 0 .. 2 {
		x := <-ich or { break }
		println('loop 0..2 | x: ${x} | closed: ${ich.closed}')
	}
	ich.close()
	for {
		x := <-ich or { break }
		println('final loop | x: ${x} | closed: ${ich.closed}')
	}
	println(ch.try_push(1))
	ch.close()
	println(ch.try_push(1))
	c2 := chan f64{}
	spawn fn (the_channel chan f64) {
		time.sleep(5 * time.millisecond)
		the_channel <- 1.0
	}(c2)
	select {
		a := <-c2 {
			println('> a: ${a}')
		}
		500 * time.millisecond {
			println('timeout')
		}
	}
	c3 := chan int{}
	select {
		v := <-c3 {
			println('got ${v}')
		}
		else {
			println('nothing ready')
		}
	}
	h := spawn fn () int {
		return 7
	}()
	println(h.wait())
}

// { dg-do run }
// { dg-output-file "conc4.out" }
