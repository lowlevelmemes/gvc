// { dg-output-file "iterator-copy-1.out" }
// Immutable iterators are copied for iteration, also when an interface
// that declares `next` holds them.
struct Packet {
	pid int
}

struct Reader {
mut:
	index int
}

fn (mut r Reader) next() ?&Packet {
	if r.index >= 2 {
		return none
	}
	r.index++
	return &Packet{
		pid: 3 - r.index
	}
}

interface Counter {
mut:
	idx int
	next() ?int
}

struct Squares {
mut:
	idx int
}

fn (mut s Squares) next() ?int {
	if s.idx >= 3 {
		return none
	}
	s.idx++
	return s.idx * s.idx
}

fn collect(c Counter) []int {
	mut out := []int{}
	for x in c {
		out << x
	}
	return out
}

fn main() {
	r := Reader{}
	for mut packet in r {
		println(packet.pid)
	}
	println(r.index)
	println(collect(Squares{}))
}
