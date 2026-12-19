// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// The str() of an interface that declares it, for a type without one, leaves
// out the names of aliases and interfaces.
interface Any {}

interface Stringer {
	str() string
}

enum Color {
	red
	green
}

type Num = int
type Text = string
type Ints = []int
type Sum = int | string
type Hue = Color

struct Inner {
	x int
	t Text
}

type InnerAlias = Inner

struct Box {
	a   Any
	b   Any
	n   Num
	t   Text
	s   string
	is  Ints
	su  Sum
	h   Hue
	i   Inner
	ia  InnerAlias
	r   &Inner
	o   ?int
	on  ?int
	oa  ?Num
	arr []Any
	m   map[string]Any
	ms  map[string]Num
	ss  []Sum
	f   f64
	c   rune
	fx  [2]Num
	fnn fn (int) int = unsafe { nil }
}

fn main() {
	b := Box{
		a:   Any(Inner{1, 'q'})
		b:   Any('hi')
		n:   5
		t:   'tt'
		s:   'ss'
		is:  [1, 2]
		su:  Sum('x')
		h:   Hue(Color.green)
		i:   Inner{2, 'w'}
		ia:  InnerAlias(Inner{3, 'e'})
		r:   &Inner{4, 'r'}
		o:   7
		oa:  Num(8)
		arr: [Any(1), Any('two')]
		m:   {
			'k': Any(3)
		}
		ms:  {
			'z': Num(9)
		}
		ss:  [Sum(1), Sum('s')]
		f:   1.5
		c:   `c`
		fx:  [Num(1), Num(2)]!
	}
	println(b)
	println('-----')
	println(Stringer(b).str())
	println('-----')
	println('${Any(b)}')
}

// { dg-output-file "strict-print-boxed-1.out" }
