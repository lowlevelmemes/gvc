// With -fv-strictly-conforming, what gvc refuses and the official V compiler
// accepts is accepted, and warned or noted about where the official
// compiler warns or notes, while what both refuse is still refused.
// { dg-options "-fv-strictly-conforming" }
module main

struct S {
	x int
}

struct Node {
	next &Node
	v    int
}

struct Handler {
	cb fn () int
}

interface Shape {
	area() int
}

struct Shaped {
	s Shape
}

struct Item {
	n int
}

struct Inner {
mut:
	n int
}

struct Outer {
	inner Inner
}

fn (mut i Inner) bump() {
	i.n++
}

union Bits {
	i u64
	b [8]u8
}

type Sum = Item | S

type F = fn () int

@[unsafe]
fn risky() int {
	return 1
}

@[before_vinit] // { dg-warning "unknown attribute 'before_vinit'" }
fn early() []int {
	return [1, 2]
}

fn compute() u64 {
	return 7
}

@[_linker_section: '.vdata']
__global request = compute()

__global null_node &Node

fn take(s &S) int {
	return s.x
}

fn show(a []int) int {
	return a.len
}

fn main() {
	s := S{3}
	vp := voidptr(&s)
	a := &u8(vp) // { dg-warning "casting 'voidptr' to '&u8' is only allowed in 'unsafe' code" }
	b := &S(vp)
	mut r := &S(unsafe { nil })
	r = vp
	n := take(vp)
	h := &S(u64(vp) + 8)
	f1 := F(u64(16)) // { dg-warning "casting a number to the function type 'F' is only allowed in 'unsafe' code" }
	f2 := F(vp)
	refs := []&int{len: 2} // { dg-warning "arrays of references need to be initialized right away" }
	fns := []fn () int{len: 2}
	nodes := []Node{len: 1} // { dg-message "reference field 'Node.next' must be initialized" }
	hd := Handler{} // { dg-message "uninitialized 'fn' struct fields are not allowed" }
	sh := Shaped{} // { dg-message "interface field 'Shaped.s' must be initialized" }
	bits := Bits{
		i: 5
	}
	low := bits.b[0] // { dg-warning "reading a union field \\(or its address\\) requires 'unsafe'" }
	k := risky() // { dg-warning "function 'risky' must be called from an 'unsafe' block" }
	asm amd64 {
		nop
	}
	mut arr := [1, 2]
	arr.len++
	arr.cap = 2
	arr.len = 1 // { dg-error "'arr.len' cannot be modified outside 'unsafe'" }
	base := [1, 2, 3]
	mut al := base
	al[0]++
	al.sort()
	al[1] = 5 // { dg-error "'al' aliases mutable data from an immutable value" }
	mut items := [Item{1}]
	pf := &items[0].n
	pe := &items[0] // { dg-error "cannot take the address of mutable array elements" }
	mut o := Outer{}
	o.inner.bump()
	main := 4 // { dg-error "duplicate of a module name 'main'" }
	// { dg-warning "shadows a function" "" { target *-*-* } .-1 }
	mut su := Sum(S{1})
	if mut su is S {
		q := &su.x
		println(*q)
	}
	mp := map[string]&S{}
	mv := mp['a'] // { dg-warning "accessing a pointer map value requires an 'or \\{\\}' block" }
	mi := map[string]Shape{}
	iv := mi['a']
	shared sa := [1, 2]
	sa << 3
	shared m := map[string]int{}
	shared m2 := map[string]int{}
	for key, val in m {
		println('${key} ${val}')
	}
	if v := m['a'] {
		println(v)
	}
	two := m['a'] + m2['b']
	m['a'] = m2['b'] // { dg-error "'m2' is 'shared' and cannot be locked automatically while 'm' is" }
	shown := show(sa) // { dg-error "'sa' is 'shared' and must be 'rlock'ed or 'lock'ed to be passed as non-mut argument" }
	shared cs := Inner{}
	read := cs.n
	cs.n = 5 // { dg-error "'cs' is 'shared' and needs an explicit 'lock' or 'rlock' block" }
	c := Item(s) // { dg-error "cannot convert struct 'S' to struct 'Item'" }
	nd := unsafe { Node{} } // { dg-error "reference field 'Node.next' must be initialized" }
	println('${voidptr(a)} ${voidptr(b)} ${voidptr(r)} ${n} ${voidptr(h)} ${voidptr(f1)} ${voidptr(f2)}')
	println('${refs.len} ${fns.len} ${nodes.len} ${voidptr(hd.cb)} ${voidptr(&sh)} ${low} ${k} ${arr} ${al} ${*pf} ${voidptr(pe)}')
	println('${o.inner.n} ${main} ${voidptr(mv)} ${voidptr(&iv)} ${two} ${shown} ${read} ${c.n} ${nd.v} ${early()} ${request}')
	println(voidptr(null_node))
}
