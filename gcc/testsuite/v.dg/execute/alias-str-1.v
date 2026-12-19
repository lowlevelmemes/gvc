// Values of aliases print as the official compiler prints them: those of
// aggregates as `Alias(value)`, those of numbers, strings and enums as
// their values, except as struct fields, as option payloads and as sum
// variants, which keep the name of the alias; and the keys and values of
// maps without it.
module main

type MyInt = int
type MyInt2 = MyInt
type MyF = f64
type MyB = bool
type MyR = rune
type MyStr = string
type MyArr = []int
type MyAA = MyArr
type MyFix = [2]int
type MyMap = map[string]int

struct Pt {
	x int
}

fn (p Pt) str() string {
	return 'PT${p.x}'
}

struct Qt {
	y int
}

type MyPt = Pt
type MyQt = Qt
type MyQPtr = &Qt

enum Col {
	red
	blue
}

type MyCol = Col
type Sum = MyArr | MyInt | MyStr
type MySum = Sum

interface Any {}

struct Holder {
	a MyF
	b MyB
	c MyR
	d MyArr
	e MyFix
	f MyMap
	g MyQt
	h MyCol
	i MySum
	j MyAA
	k []MyArr
	l ?MyArr
	m ?MyQt
	n MyInt2
	o map[string]MyInt
	p [2]MyInt
	q MyPt
	r MyQPtr
	s map[MyStr]MyQt
	t Any
	u []MyStr
	v []?MyStr
	w ?MyStr
	x MyStr
	y ?MyInt
}

fn main() {
	println(MyInt(3))
	println(MyF(1.5))
	println(MyB(true))
	println(MyR(`a`))
	println(MyStr('s'))
	println(MyCol(.blue))
	println(MyArr([1, 2]))
	println(MyFix([1, 2]!))
	println(MyMap({
		'a': 1
	}))
	println(MyQt(Qt{3}))
	println(MyPt(Pt{4}))
	println(MySum(Sum(MyInt(5))))
	println(MyAA(MyArr([7])))
	q := Qt{8}
	println(MyQPtr(&q))
	println(?MyInt(MyInt(9)))
	println(?MyStr(MyStr('x')))
	println(?MyArr(MyArr([10])))
	mut ys := []?MyInt{}
	ys << ?MyInt(MyInt(11))
	println(ys)
	mut nested := [][]MyArr{}
	nested << [MyArr([12])]
	println(nested)
	println([MyStr('w')])
	println([MyQt(Qt{13})])
	println({
		'z': MyArr([14])
	})
	println(Sum(MyArr([15])))
	println(Sum(MyStr('v')))
	println([Sum(MyInt(16))])
	println(Any(MyInt(17)))
	println(Any(MyArr([18])))
	println('${MyF(2.5)} ${MyArr([19])} ${MyQt(Qt{20})}')
	x := MyArr([21])
	println(x.str())
	println(Holder{
		a: 1.5
		b: true
		c: `b`
		d: [1]
		e: [3, 4]!
		f: {
			'q': 2
		}
		g: Qt{5}
		h: .red
		i: Sum(MyStr('s'))
		j: MyArr([6])
		k: [MyArr([8])]
		l: MyArr([9])
		m: MyQt(Qt{10})
		n: 22
		o: {
			'w': MyInt(23)
		}
		p: [MyInt(24), 25]!
		q: Pt{26}
		r: &q
		s: {
			MyStr('k'): MyQt(Qt{27})
		}
		t: Any(MyArr([28]))
		u: [MyStr('s')]
		v: [?MyStr(MyStr('t'))]
		w: MyStr('u')
		x: 'v'
		y: MyInt(29)
	})
}

// { dg-output-file "alias-str-1.out" }
