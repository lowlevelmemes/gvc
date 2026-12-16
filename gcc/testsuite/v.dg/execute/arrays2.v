struct User {
	age  int
	name string
}

fn pair() (int, int) {
	return 2, 3
}

fn digits(a int, b int, c int) int {
	return a * 100 + b * 10 + c
}

fn main() {
	base := [1, 2]
	a := [...base, 3, 4]
	println(a)
	mut b := [...base]
	b << 99
	println(base)
	println(b)
	mut c := [0]
	c << base
	println(c)
	arr := [1, 2, 3]
	println(arr[10] or { -1 })
	if v := arr[1] {
		println('got ${v}')
	}
	if _ := arr[5] {
		println('bad')
	} else {
		println('none at 5')
	}
	d := [0, 1, 2, 3, 4, 5, 6, 7, 8, 9]
	println(d#[-3..])
	println(d#[-20..])
	println(d#[-20..-8])
	println(d#[..-3])
	println(d#[20..10])
	files := ['pippo.jpg', '01.bmp', '_v.txt', 'img_02.jpg', 'img_01.JPG']
	println(files.filter(it#[-4..].to_lower() == '.jpg').map(it.to_upper()))
	mut users := [User{21, 'Bob'}, User{65, 'Bob'}, User{25, 'Alice'}]
	users.sort_with_compare(fn (a &User, b &User) int {
		if a.name == b.name {
			if a.age < b.age {
				return 1
			}
			if a.age > b.age {
				return -1
			}
			return 0
		}
		if a.name < b.name {
			return -1
		}
		return 1
	})
	println(users.map(it.name + it.age.str()))
	nums := [3, 1, 2]
	println(nums.sorted())
	println(nums.sorted(a > b))
	println(nums)
	mut m := [1, 2, 3]
	m.sort(|x, y| x > y)
	println(m)
	println(m.map(|x| x * 10))
	println(digits(pair(), 4))
	println(digits(1, pair()))
	fnums3 := [1, 10, 100]!
	println(fnums3)
	println(typeof(fnums3).name)
	anums := fnums3[..]
	println(typeof(anums).name)
	mut fixed := [4]int{}
	println(copy(mut fixed, arr))
	println(fixed)
	mut buf := []u8{len: 3}
	copy(mut buf, 'hello')
	println(buf.bytestr())
	println([1, 2, 3].any(it == 2))
	println([1, 2, 3].all(it >= 2))
	for u in &users {
		println(u.name)
	}
	count := []int{len: 4, init: index}
	println(count)
	println([3, 1].repeat(2))
	mut q := [1, 2, 3, 4, 5]
	q.delete_many(1, 2)
	println(q)
	q.prepend([7, 8])
	println(q)
	q.insert(1, [9])
	println(q)
}

// { dg-do run }
// { dg-output-file "arrays2.out" }
