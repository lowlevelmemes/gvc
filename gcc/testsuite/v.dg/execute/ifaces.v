struct Dog {
	breed string
}

fn (d Dog) speak() string {
	return 'woof'
}

struct Cat {
	breed string
}

fn (c Cat) speak() string {
	return 'meow'
}

interface Speaker {
	breed string
	speak() string
}

interface Something {}

fn announce(s Something) {
	if s is Dog {
		println('a ${s.breed} dog')
	} else if s is Cat {
		println('a cat speaks ${s.speak()}')
	} else {
		println('something else')
	}
}

interface Bar {
mut:
	write(string) string
}

struct Writer {
mut:
	count int
}

fn (mut w Writer) write(s string) string {
	w.count++
	return '${s}${w.count}'
}

interface Adoptable {}

fn (a Adoptable) speak() string {
	return 'adopt me!'
}

interface IFoo {
	foo() string
}

interface IBar {
	bar() string
}

struct SFoo {}

fn (sf SFoo) foo() string {
	return 'foo'
}

struct SFooBar {}

fn (sfb SFooBar) foo() string {
	return 'foo2'
}

fn (sfb SFooBar) bar() string {
	return 'bar'
}

fn main() {
	dog := Dog{'Leonberger'}
	cat := Cat{'Siamese'}
	mut arr := []Speaker{}
	arr << dog
	arr << cat
	for item in arr {
		println('a ${item.breed} says: ${item.speak()}')
	}
	announce(dog)
	announce(cat)
	announce(5)
	mut b := Bar(Writer{})
	println(b.write('x'))
	println(b.write('y'))
	a := Adoptable(cat)
	println(a.speak())
	if a is Cat {
		println(a.speak())
	}
	mut fs := []IFoo{}
	fs << SFoo{}
	fs << SFooBar{}
	for f in fs {
		println(f.foo())
		if f is IBar {
			println(f.bar())
		}
	}
	sp := Speaker(dog)
	d2 := sp as Dog
	println(d2.breed)
	println(sp is Dog)
	println(sp is Cat)
}

// { dg-do run }
// { dg-output-file "ifaces.out" }
