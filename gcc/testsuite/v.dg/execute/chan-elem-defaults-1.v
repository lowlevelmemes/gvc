// The elements of arrays of channels and maps start out as channels and
// maps of their own, also in fixed arrays of them and in fields.  The
// official compiler leaves those of dynamic arrays and of nested fixed
// arrays null, and crashes on them.
struct Box {
	chans [2]chan int
	maps  [2]map[string]int
}

fn listen(ch chan int) int {
	return <-ch
}

fn main() {
	chans := [3]chan int{}
	println(typeof(chans).name)
	mut ts := []thread int{}
	for i in 0 .. chans.len {
		ts << spawn listen(chans[i])
	}
	for i, ch in chans {
		ch <- i * 10
	}
	println(ts.wait())
	dyn := []chan string{len: 2}
	dyn[1].close()
	println('${dyn[0].closed} ${dyn[1].closed}')
	nested := [2][2]chan int{}
	nested[1][0].close()
	println('${nested[0][0].closed} ${nested[1][0].closed}')
	maps := [2]map[string]int{}
	mut m := maps[0]
	m['x'] = 1
	println(maps)
	dmaps := []map[string]int{len: 2}
	mut n := dmaps[1]
	n['y'] = 2
	println(dmaps)
	b := Box{}
	b.chans[1].close()
	println('${b.chans[0].closed} ${b.chans[1].closed}')
	mut bm := b.maps[1]
	bm['z'] = 3
	println(b.maps)
}

// { dg-output-file "chan-elem-defaults-1.out" }
