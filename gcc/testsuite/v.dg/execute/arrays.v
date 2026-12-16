struct User {
	age  int
	name string
}

fn main() {
	mut nums := [1, 2, 3]
	nums << 4
	nums << [5, 6, 7]
	println(nums)
	println(nums.len)
	println(nums[0])
	nums[1] = 5
	println(nums)
	mut names := ['John']
	names << 'Peter'
	names << 'Sam'
	println(names)
	println('Alex' in names)
	a := []int{len: 5, init: -1}
	println(a)
	count := []int{len: 4, init: index}
	println(count)
	square := []int{len: 6, init: index * index}
	println(square)
	mut numbers := []int{cap: 1000}
	println(numbers.len)
	for i in 0 .. 10 {
		numbers << i
	}
	println(numbers)
	base := [1, 2]
	b := [...base, 3, 4]
	println(b)
	mut mat := [][]int{len: 2, init: []int{len: 3}}
	mat[0][1] = 2
	println(mat)
	even := numbers.filter(it % 2 == 0)
	println(even)
	words := ['hello', 'world']
	upper := words.map(it.to_upper())
	println(upper)
	upper_fn := words.map(fn (w string) string {
		return w.to_upper()
	})
	println(upper_fn)
	println(nums.any(it == 2))
	println(nums.all(it >= 2))
	mut s := [3, 1, 2]
	s.sort()
	println(s)
	s.sort(a > b)
	println(s)
	mut users := [User{21, 'Bob'}, User{20, 'Zarkon'}, User{25, 'Alice'}]
	users.sort(a.age < b.age)
	println(users.map(it.name))
	users.sort(a.name > b.name)
	println(users.map(it.name))
	n := [0, 10, 20, 30, 40]
	println(n[1..4])
	println(n[..4])
	println(n[1..])
	x := [0, 1, 2, 3, 4, 5, 6, 7, 8, 9]
	println(x#[-3..])
	println(x#[-20..-8])
	println(x#[..-3])
	println(x#[20..10])
	mut fixed := [3]int{}
	fixed[0] = 1
	fixed[1] = 10
	fixed[2] = 100
	println(fixed)
	println(typeof(fixed).name)
	f3 := [1, 10, 100]!
	println(f3.len)
	anums := fixed[..]
	println(anums)
	println(typeof(anums).name)
	mut q := [1, 2, 3, 4, 5]
	q.insert(0, 0)
	q.delete(5)
	println(q)
	println(q.first())
	println(q.last())
	println(q.pop())
	println(q)
	println(q.reverse())
	println(['a', 'b', 'c'].join('-'))
	println(q.contains(3))
	println(q.index(3))
	println([1, 2] == [1, 2])
	println([1, 2] != [1, 3])
	mut c := q.clone()
	c[0] = 99
	println(q[0])
	println(c[0])
	r := [1, 2, 3].repeat(2)
	println(r)
	mut buf := []u8{len: 3}
	copy(mut buf, 'hello'.bytes())
	println(buf.bytestr())
	println([1.5, 2.0])
	println(['a'])
	e := []string{}
	println(e)
}

// { dg-do run }
// { dg-output-file "arrays.out" }
