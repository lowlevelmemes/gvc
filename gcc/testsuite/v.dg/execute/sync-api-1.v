// The sync module, compared with the official one.
import sync
import time

@[heap]
struct Acc {
mut:
	items []string
}

struct Pt {
	x int
	y int
}

fn chan_part() {
	mut ch := sync.new_channel[int](2)
	println('cap=${ch.cap} len=${ch.len()} closed=${ch.closed()}')
	a := 11
	b := 22
	c := 33
	unsafe { ch.push(&a) }
	println('try b: ${unsafe { ch.try_push(&b) }}')
	println('try c: ${unsafe { ch.try_push(&c) }}')
	println('len=${ch.len()}')
	mut out := 0
	println('pop ${unsafe { ch.pop(&out) }} ${out}')
	println('try_pop ${unsafe { ch.try_pop(&out) }} ${out}')
	println('try_pop empty ${unsafe { ch.try_pop(&out) }}')
	unsafe { ch.push(&c) }
	ch.close()
	println('closed=${ch.closed()} try_push=${unsafe { ch.try_push(&a) }}')
	println('pop ${unsafe { ch.pop(&out) }} ${out}')
	println('pop closed ${unsafe { ch.pop(&out) }}')
	println('try_pop closed ${unsafe { ch.try_pop(&out) }}')

	mut u := sync.new_channel[Pt](0)
	p := Pt{1, 2}
	println('unbuffered try_push: ${unsafe { u.try_push(&p) }}')
	mut got := Pt{}
	println('unbuffered try_pop: ${unsafe { u.try_pop(&got) }}')

	// channel_select
	mut c1 := sync.new_channel[int](1)
	mut c2 := sync.new_channel[int](1)
	v := 5
	unsafe { c2.push(&v) }
	mut r1 := 0
	mut r2 := 0
	mut chans := [c1, c2]
	mut objs := [voidptr(&r1), voidptr(&r2)]
	i := unsafe { sync.channel_select(mut chans, [.pop, .pop], mut objs, 0) }
	println('select i=${i} r2=${r2}')
	println('select none ready: ${unsafe { sync.channel_select(mut chans, [.pop, .pop], mut objs,
		0) }}')
	println('select timeout: ${unsafe { sync.channel_select(mut chans, [.pop, .pop], mut objs,
		20 * time.millisecond) }}')
	w := 9
	mut objs2 := [voidptr(&w), voidptr(&r2)]
	println('select push: ${unsafe { sync.channel_select(mut chans, [.push, .pop], mut objs2,
		0) }} len=${c1.len()}')
	c1.close()
	c2.close()
	println('select closed: ${unsafe { sync.channel_select(mut chans, [.pop, .pop], mut objs,
		0) }}')
	println('select closed wait: ${unsafe { sync.channel_select(mut chans, [.pop, .pop], mut objs,
		1000 * time.millisecond) }} r1=${r1}')
	println('select closed skip: ${unsafe { sync.channel_select(mut chans, [.pop, .pop], mut objs,
		-1) }}')
	mut d := sync.Direction.push
	println('dir ${d} ${sync.Direction.pop}')
	d = .pop
	_ = d
}

fn barrier_part() {
	mut b := sync.new_barrier(4)
	mut threads := []thread bool{}
	for _ in 0 .. 3 {
		threads << spawn fn [mut b] () bool {
			return b.wait()
		}()
	}
	me := b.wait()
	mut leaders := if me { 1 } else { 0 }
	for r in threads.wait() {
		if r {
			leaders++
		}
	}
	println('barrier leaders=${leaders}')
	// reuse
	mut t2 := []thread bool{}
	for _ in 0 .. 3 {
		t2 << spawn fn [mut b] () bool {
			return b.wait()
		}()
	}
	me2 := b.wait()
	mut l2 := if me2 { 1 } else { 0 }
	for r in t2.wait() {
		if r {
			l2++
		}
	}
	println('barrier round 2 leaders=${l2}')
}

fn latch_part() {
	mut l := sync.new_latch(3)
	println('latch count=${l.count()}')
	mut th := []thread{}
	for _ in 0 .. 3 {
		th << spawn fn [mut l] () {
			l.count_down()
		}()
	}
	l.wait()
	th.wait()
	println('latch count=${l.count()}')
	l.count_down()
	println('latch count after extra=${l.count()}')
	mut z := sync.new_latch(0)
	z.wait()
	println('zero latch ok')
}

fn phaser_part() {
	mut p := sync.new_phaser()
	println('phase=${p.phase_number()} empty arrive=${p.arrive_and_wait()}')
	p.register()
	p.register()
	t := spawn fn [mut p] () u64 {
		return p.arrive_and_wait()
	}()
	me := p.arrive_and_wait()
	println('phaser me=${me} other=${t.wait()} now=${p.phase_number()}')
	p.register()
	println('deregister=${p.arrive_and_deregister()} phase=${p.phase_number()}')
	println('deregister=${p.arrive_and_deregister()} phase=${p.phase_number()}')
	println('deregister=${p.arrive_and_deregister()} phase=${p.phase_number()}')
	println('deregister empty=${p.arrive_and_deregister()}')
}

fn stamped_part() {
	mut l := sync.new_stamped_lock()
	s := l.try_optimistic_read()
	println('stamp=${s} valid=${l.validate(s)} zero valid=${l.validate(0)}')
	l.write_lock()
	println('during write stamp=${l.try_optimistic_read()} valid=${l.validate(s)}')
	l.write_unlock()
	s2 := l.try_optimistic_read()
	println('after write stamp=${s2} old valid=${l.validate(s)} new valid=${l.validate(s2)}')
	l.read_lock()
	l.read_lock()
	println('readers stamp=${l.try_optimistic_read()}')
	l.read_unlock()
	l.read_unlock()
	mut counter := 0
	mut ths := []thread{}
	for _ in 0 .. 4 {
		ths << spawn fn [mut l] () {
			for _ in 0 .. 100 {
				l.write_lock()
				l.write_unlock()
			}
		}()
	}
	ths.wait()
	counter++
	println('stamp after 400 writes=${l.try_optimistic_read()} ${counter}')
}

fn parker_part() {
	mut p := sync.new_parker()
	me := sync.thread_id()
	p.unpark(me)
	p.park() // returns at once: permit
	println('park with permit ok')
	ch := chan u64{cap: 1}
	t := spawn fn [mut p, ch] () {
		ch <- sync.thread_id()
		p.park()
	}()
	tid := <-ch
	time.sleep(20 * time.millisecond)
	p.unpark(tid)
	t.wait()
	println('parked thread woken, ids differ=${tid != me}')
}

fn once_part() {
	mut o := sync.new_once_lock[string]()
	println('get=${o.get()}')
	println('set=${o.set('a')} set again=${o.set('b')} get=${o.get()}')
	mut o2 := sync.new_once_lock[int]()
	println('get_or_init=${o2.get_or_init(fn () int {
		return 42
	})} again=${o2.get_or_init(fn () int {
		return 7
	})}')
	mut n := 0
	mut lz := sync.new_lazy_lock[[]int](fn () []int {
		return [1, 2, 3]
	})
	println('lazy=${lz.get()} ${lz.get()}')
	mut mt := sync.new_many_times(3)
	println('times=${mt.times} count=${mt.count}')
	for _ in 0 .. 5 {
		mt.do(fn () {
			println('many times')
		})
	}
	println('count=${mt.count}')
	mut dflt := sync.ManyTimes{}
	dflt.do(fn () {
		println('default once')
	})
	dflt.do(fn () {
		println('default twice?')
	})
	n++
	_ = n
}

fn counter_part() {
	mut c := &sync.ShardedCounter{}
	mut ths := []thread{}
	for i in 0 .. 8 {
		ths << spawn fn [mut c, i] () {
			for _ in 0 .. 1000 {
				c.add(u64(i))
			}
		}()
	}
	ths.wait()
	c.add(5)
	println('sharded=${c.value()}')
	mut sl := sync.new_spin_lock()
	println('try=${sl.try_lock()} again=${sl.try_lock()}')
	sl.unlock()
	mut total := 0
	mut t2 := []thread{}
	for _ in 0 .. 4 {
		t2 << spawn fn [mut sl] () {
			for _ in 0 .. 1000 {
				sl.lock()
				sl.unlock()
			}
		}()
	}
	t2.wait()
	total++
	sl.destroy()
	println('spin ok ${total}')
}

fn map_part() {
	mut m := sync.new_map[string, int]()
	m.store('a', 1)
	m.store('b', 2)
	v, ok := m.load('a')
	println('load a=${v} ${ok}')
	v2, ok2 := m.load('zz')
	println('load zz=${v2} ${ok2}')
	println('has b=${m.has('b')} len=${m.len()} keys=${m.keys()} values=${m.values()}')
	m.delete('a')
	println('after delete keys=${m.keys()}')
	m.clear()
	println('after clear len=${m.len()}')
	mut pm := sync.new_map[int, &Pt]()
	pv, pok := unsafe { pm.load(3) }
	println('ptr load nil=${pv == unsafe { nil }} ${pok}')

	cm := sync.new_concurrent_map[string, int]()
	for i, w in ['one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten'] {
		cm.store(w, i + 1)
	}
	println('cm len=${cm.len()} load two=${cm.load('two')} load x=${cm.load('x')}')
	lv, lok := cm.load_or_store('two', 99)
	println('load_or_store two=${lv} ${lok}')
	nv, nok := cm.load_or_store('eleven', 11)
	println('load_or_store eleven=${nv} ${nok}')
	cm.delete('one')
	mut seen := &Acc{}
	cm.range(fn [mut seen] (k string, v int) bool {
		seen.items << '${k}=${v}'
		return true
	})
	println('range=${seen.items}')
	mut first := &Acc{}
	cm.range(fn [mut first] (k string, v int) bool {
		first.items << k
		return first.items.len < 3
	})
	println('range stop=${first.items}')
	im := sync.new_concurrent_map[int, string]()
	for i in 0 .. 12 {
		im.store(i * 7, 'v${i}')
	}
	mut iseen := &Acc{}
	im.range(fn [mut iseen] (k int, v string) bool {
		iseen.items << k.str()
		return true
	})
	println('int range=${iseen.items}')
}

fn tls_part() ! {
	mut t := sync.new_tls[int](42)!
	println('tls get=${t.get()!}')
	t.set(7)!
	th := spawn fn [mut t] () int {
		return t.get() or { -1 }
	}()
	println('other thread=${th.wait()} mine=${t.get()!}')
	mut f := sync.new_tls[f64](1.5)!
	println('f64=${f.get()!}')
	mut r := sync.new_tls[rune](`é`)!
	println('rune=${r.get()!}')
	mut neg := sync.new_tls[i8](-3)!
	println('i8=${neg.get()!}')
	t.destroy()!
	t.get() or { println('after destroy: ${err}') }
	t.set(1) or { println('set after destroy: ${err}') }
	sync.new_tls[string]('x') or { println('string: ${err}') }
}

fn timer_part() {
	t := sync.new_timer(30 * time.millisecond)
	tm := <-t.c
	println('timer fired, year ok=${tm.year > 2000}')
	println('stop after fire=${t.stop()}')
	t2 := sync.new_timer(10 * time.second)
	println('stop running=${t2.stop()}')
	println('stop again=${t2.stop()}')
}

fn wg_part() {
	mut wg := sync.new_waitgroup()
	mut c := &sync.ShardedCounter{}
	for _ in 0 .. 5 {
		wg.go(fn [mut c] () {
			c.add(1)
		})
	}
	wg.wait()
	println('wg.go count=${c.value()}')
	mut m := sync.new_mutex()
	println(m.str().starts_with('Mutex(0x'))
	mut rw := sync.new_rwmutex()
	println(rw.str().starts_with('RwMutex(0x'))
	println(sync.thread_id() == sync.thread_id())
	cond_part()
}

@[heap]
struct Flag {
mut:
	v bool
}

fn cond_part() {
	mut m := sync.new_mutex()
	mut c := sync.new_cond(m)
	mut ready := &Flag{}
	mut th := []thread{}
	for _ in 0 .. 3 {
		th << spawn fn [mut m, mut c, ready] () {
			m.lock()
			for !ready.v {
				c.wait()
			}
			m.unlock()
		}()
	}
	time.sleep(20 * time.millisecond)
	m.lock()
	ready.v = true
	c.broadcast()
	m.unlock()
	th.wait()
	c.signal()
	println('cond broadcast ok')
}

fn main() {
	chan_part()
	barrier_part()
	latch_part()
	phaser_part()
	stamped_part()
	parker_part()
	once_part()
	counter_part()
	map_part()
	tls_part() or { println('tls error ${err}') }
	timer_part()
	wg_part()
}

// { dg-output-file "sync-api-1.out" }
