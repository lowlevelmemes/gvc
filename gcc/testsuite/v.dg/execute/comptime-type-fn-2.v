// { dg-do run }
// The examples of V's documentation, nested generated types, and type
// parameters in the structs that such functions return.

@[comptime]
fn word(bits int) type {
	if bits <= 32 {
		return u32
	}
	return u64
}

const width = 16 * 2

type Word = $comptime(word(width))

struct Packet {
	data $comptime(word(64))
}

fn widen(x $comptime(word(width))) $comptime(word(width * 2)) {
	return u64(x)
}

@[comptime]
fn choose[T](wide bool) type {
	return if wide { word(64) } else { T }
}

@[comptime]
pub fn point_type[T]() type {
	return struct {
	pub:
		x T
	}
}

@[comptime]
fn columns[T](n int) type {
	mut s := $struct()
	for i in 0 .. n {
		s.add_field('col_${i}', T)
	}
	return s
}

@[comptime]
fn table() type {
	mut s := $struct()
	s.add_field('item', columns[u16](2))
	s.add_field('label', string)
	return s
}

@[comptime]
fn collection[A, B]() type {
	return struct {
		items []B
		keys  map[string]A
	}
}

@[comptime]
fn wrapped[T]() type {
	return typeof(struct { value T }{})
}

type Small = $comptime(choose[u16](false))
type Large = $comptime(choose[u16](true))
type Point = $comptime(point_type[int]())
type SmallPoint = $comptime(point_type[u16]())
type Row = $comptime(columns[int](2))
type Table = $comptime(table())
type Collection = $comptime(collection[u16, string]())
type Wrapped = $comptime(wrapped[u8]())

fn main() {
	p := Packet{
		data: widen(u32(42))
	}
	println(typeof(p.data).name)
	println(p.data)
	println('${sizeof(Word)} ${sizeof(Small)} ${sizeof(Large)} ${sizeof(SmallPoint)}')
	q := Point{
		x: 20
	}
	row := Row{
		col_0: q.x
		col_1: 22
	}
	println(row.col_0 + row.col_1)
	t := Table{
		label: 'l'
	}
	println('${t.item.col_0} ${t.label} ${sizeof(t.item.col_1)}')
	c := Collection{
		items: ['ok']
		keys:  {
			'val': u16(23)
		}
	}
	println('${c.items[0]} ${c.keys['val']}')
	println(Wrapped{ value: 23 }.value)
}

// { dg-output-file "comptime-type-fn-2.out" }
